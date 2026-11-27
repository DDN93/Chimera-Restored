#!/usr/bin/env python3
"""Build the eight G5 manuals with embedded fonts, contents links and PDF outlines."""

import argparse
from hashlib import sha256
from html import escape
import io
from itertools import groupby
import json
from pathlib import Path
import re
import subprocess
import unicodedata

from pypdf import PdfReader
from reportlab.lib import colors
from reportlab.lib.enums import TA_RIGHT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import BaseDocTemplate, Frame, KeepInFrame, PageBreak, PageTemplate, Paragraph, Spacer, Table, TableStyle

HERE = Path(__file__).resolve().parent
SOURCE_DIR = HERE / "sources"
POPPLER = "pdftoppm"
FONT_DIR = Path("C:/Windows/Fonts")
MARGIN = 56
W, H = A4
CONTENT = W - MARGIN * 2
NAVY = colors.HexColor("#153C52")
TEAL = colors.HexColor("#005C63")
INK = colors.HexColor("#151817")
RULE = colors.HexColor("#ACC5CD")
WASH = colors.HexColor("#EDF3F5")
LOCALES = {
    "IT": ("IT", "Italiano", "GUIDA PRATICA", "Indice", "it", "segoeui.ttf", "segoeuib.ttf"),
    "EN": ("EN", "English", "PRACTICAL GUIDE", "Contents", "en", "segoeui.ttf", "segoeuib.ttf"),
    "DE": ("DE", "Deutsch", "PRAXISLEITFADEN", "Inhalt", "de", "segoeui.ttf", "segoeuib.ttf"),
    "ES": ("ES", "Español", "GUÍA PRÁCTICA", "Índice", "es", "segoeui.ttf", "segoeuib.ttf"),
    "FR": ("FR", "Français", "GUIDE PRATIQUE", "Sommaire", "fr", "segoeui.ttf", "segoeuib.ttf"),
    "JA": ("JP", "日本語", "実用ガイド", "目次", "ja", "YuGothR.ttc", "YuGothB.ttc"),
    "KO": ("KR", "한국어", "실용 가이드", "목차", "ko", "malgun.ttf", "malgunbd.ttf"),
    "ZH-TW": ("TW", "繁體中文", "實用指南", "目錄", "zh-TW", "msjh.ttc", "msjhbd.ttc"),
}
CODE = re.compile(r"`([^`]+)`")
INLINE = re.compile(r"`([^`]+)`|\*\*(.+?)\*\*|\[([^\]]+)\]\((https?://[^\s()]+)\)")
HEADING = re.compile(r"^(#{2,4})\s+(.+)$")
BULLET = re.compile(r"^\s*([-*]|\d+\.)\s+(.+)$")
TABLE_DIVIDER = re.compile(r"^\s*\|?[\s:\-]+(?:\|[\s:\-]+)+\|?\s*$")


def font(name, fname):
    pdfmetrics.registerFont(TTFont(name, str(FONT_DIR / fname), subfontIndex=0))
    return name


def normalized(text):
    return re.sub(r"\s+", "", unicodedata.normalize("NFKC", text))


def clean_title(text):
    return CODE.sub(r"\1", text).replace("**", "")


def styles_for(tag):
    locale = LOCALES[tag]
    regular = font("G5_" + tag, locale[-2])
    bold = font("G5_B_" + tag, locale[-1])
    pdfmetrics.registerFontFamily(regular, normal=regular, bold=bold, italic=regular, boldItalic=bold)
    if "G5_Mono" not in pdfmetrics.getRegisteredFontNames():
        font("G5_Mono", "consola.ttf")
        font("G5_Fallback", "segoeui.ttf")
    wrap = "CJK" if tag in {"JA", "KO", "ZH-TW"} else None
    body = ParagraphStyle("body", fontName=regular, bulletFontName=regular,
                          fontSize=11.2, leading=15.4, wordWrap=wrap,
                          textColor=INK, spaceAfter=8, allowWidows=0, allowOrphans=0)

    def s(name, **kwargs):
        return ParagraphStyle(name, parent=body, **kwargs)

    return {
        "body": body,
        "title": s("title", fontName=bold, fontSize=25, leading=30, textColor=NAVY, spaceAfter=10),
        "number": s("number", fontName=bold, fontSize=25, leading=29, textColor=NAVY, spaceAfter=0),
        "subtitle": s("subtitle", fontName=bold, fontSize=13.2, leading=18, textColor=TEAL, spaceAfter=14),
        "label": s("label", fontName=bold, fontSize=9.6, leading=13, textColor=TEAL, spaceAfter=10),
        "contents": s("contents", fontName=bold, fontSize=15.4, leading=19, textColor=NAVY,
                      spaceBefore=8, spaceAfter=5),
        "toc_text": s("toc_text", fontSize=11, leading=14, spaceAfter=0),
        "toc_number": s("toc_number", fontName=bold, fontSize=10.4, leading=14, textColor=TEAL, spaceAfter=0),
        "toc_page": s("toc_page", fontName=bold, fontSize=11, leading=14, textColor=NAVY,
                      alignment=TA_RIGHT, spaceAfter=0),
        "h2": s("h2", fontName=bold, fontSize=20, leading=25, textColor=NAVY, spaceAfter=0),
        "h3": s("h3", fontName=bold, fontSize=15.1, leading=19, textColor=NAVY,
                 spaceBefore=7, spaceAfter=6, keepWithNext=True),
        "h4": s("h4", fontName=bold, fontSize=12.4, leading=17, textColor=NAVY,
                 spaceBefore=4, spaceAfter=5, keepWithNext=True),
        "chapter_no": s("chapter_no", fontName=bold, fontSize=11.4, leading=25, textColor=TEAL, spaceAfter=0),
        "quote": s("quote", fontSize=11.1, leading=16.5, spaceAfter=0),
        "table_header": s("table_header", fontName=bold, fontSize=10.7, leading=15,
                          textColor=colors.white, spaceAfter=0),
        "cell": s("cell", fontSize=10.8, leading=14.5, spaceAfter=0),
        "key_cell": s("key_cell", fontSize=10.8, leading=14.5, textColor=NAVY, spaceAfter=0),
        "bullet": s("bullet", leftIndent=17, firstLineIndent=0, bulletIndent=2, spaceAfter=5),
        "code": s("code", fontName="G5_Mono", fontSize=10, leading=14, textColor=NAVY, spaceAfter=0),
    }


def encoded(text, font_name):
    coverage = pdfmetrics.getFont(font_name).face.charToGlyph
    result = []
    for in_font, characters in groupby(text, key=lambda c: ord(c) in coverage):
        run = escape("".join(characters))
        result.append(run if in_font else f'<font name="G5_Fallback">{run}</font>')
    return "".join(result)


def inline(text, style):
    if "<br>" in text:
        return "<br/>".join(inline(s, style) for s in text.split("<br>"))
    parts = []
    end = 0
    for m in INLINE.finditer(text):
        parts.append(encoded(text[end:m.start()], style.fontName))
        if m[1] is not None:
            is_mono = all(ord(c) in pdfmetrics.getFont("G5_Mono").face.charToGlyph for c in m[1])
            code_face = "G5_Mono" if is_mono else style.fontName
            parts.append(f'<font name="{code_face}">{encoded(m[1], code_face)}</font>')
        elif m[2] is not None:
            parts.append("<b>" + inline(m[2], style) + "</b>")
        else:
            parts.append(f'<link href="{escape(m[4], quote=True)}" color="#005C63">{encoded(m[3], style.fontName)}</link>')
        end = m.end()
    parts.append(encoded(text[end:], style.fontName))
    return "".join(parts)


def para(text, style, bullet=None):
    return Paragraph(inline(text, style), style, bulletText=bullet)


def parse_document(path):
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    if not lines or not lines[0].startswith("# G5"):
        raise ValueError(f"{path}: first line must identify G5")
    full_title = lines[0][2:].strip()
    short_title = re.sub(r"^G5\s*(?:[—–\-:]\s*)?", "", full_title).strip()
    chunks = []
    chapter = None
    front = []
    fenced = False
    for line in lines[1:]:
        if line.startswith("```"):
            fenced = not fenced
        if line.startswith("## ") and not fenced:
            label = clean_title(line[3:].strip())
            m = re.match(r"^(\d{2})\s*(?:[·.\-—–]\s*)?(.+)$", label)
            index, title = (m[1], m[2]) if m else ("", label)
            chapter = {"key": f"chapter-{len(chunks) + 1}", "number": index, "title": title, "lines": []}
            chunks.append(chapter)
        elif chapter is None:
            front.append(line)
        else:
            chapter["lines"].append(line)
    if fenced or not chunks:
        raise ValueError(f"{path}: malformed or missing chapters")
    paragraphs = [p.strip() for p in re.split(r"\n\s*\n", "\n".join(front)) if p.strip()]
    subtitle = paragraphs[0].removeprefix("> ").strip() if paragraphs else ""
    intro = [" ".join(x.splitlines()) for x in paragraphs[1:]]
    return full_title, short_title, subtitle, intro, chunks


def chapter_heading(chapter, styles):
    label = chapter["number"]
    title = para(chapter["title"], styles["h2"])
    row = [[para(label, styles["chapter_no"]), title]] if label else [[title]]
    widths = [42, CONTENT - 42] if label else [CONTENT]
    block = Table(row, colWidths=widths, hAlign="LEFT", style=TableStyle([
        ("LEFTPADDING", (0, 0), (-1, -1), 0), ("RIGHTPADDING", (0, 0), (-1, -1), 0),
        ("TOPPADDING", (0, 0), (-1, -1), 0), ("BOTTOMPADDING", (0, 0), (-1, -1), 10),
        ("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), .75, TEAL),
    ]))
    block.g5_chapter = chapter
    block.keepWithNext = True
    return block


def boxed(contents):
    box = Table([[contents]], colWidths=[CONTENT], hAlign="LEFT", style=TableStyle([
        ("BACKGROUND", (0, 0), (-1, -1), WASH), ("LINEBEFORE", (0, 0), (0, -1), 2.4, TEAL),
        ("LEFTPADDING", (0, 0), (-1, -1), 12), ("RIGHTPADDING", (0, 0), (-1, -1), 12),
        ("TOPPADDING", (0, 0), (-1, -1), 8), ("BOTTOMPADDING", (0, 0), (-1, -1), 8),
    ]))
    return [box, Spacer(1, 10)]


def markdown_rows(rows, styles):
    matrix = [[cell.strip() for cell in x.strip().strip("|").split("|")] for x in rows]
    columns = len(matrix[0])
    if columns < 2 or any(len(row) != columns for row in matrix):
        raise ValueError(f"Malformed Markdown table: {rows[0]}")
    fractions = [0.35, 0.65] if columns == 2 else [1 / columns] * columns
    cells = [[para(value, styles["table_header" if i == 0 else "key_cell" if j == 0 else "cell"])
              for j, value in enumerate(row)] for i, row in enumerate(matrix)]
    return Table(cells, colWidths=[CONTENT * f for f in fractions], repeatRows=1, splitByRow=True,
                 hAlign="LEFT", style=TableStyle([
                     ("BACKGROUND", (0, 0), (-1, 0), NAVY),
                     ("ROWBACKGROUNDS", (0, 1), (-1, -1), [colors.white, WASH]),
                     ("VALIGN", (0, 0), (-1, -1), "TOP"),
                     ("LEFTPADDING", (0, 0), (-1, -1), 9), ("RIGHTPADDING", (0, 0), (-1, -1), 8),
                     ("TOPPADDING", (0, 0), (-1, -1), 5), ("BOTTOMPADDING", (0, 0), (-1, -1), 5),
                     ("LINEBELOW", (0, 1), (-1, -1), .45, RULE),
                 ]))


def chapter_flowables(lines, styles):
    story = []
    while lines:
        first, *rest = lines
        if not first.strip():
            lines = rest
            continue
        if first.startswith("```"):
            end = next(i for i, x in enumerate(rest) if x.startswith("```"))
            code_rows = rest[:end] or [""]
            styled = [Paragraph(escape(x).replace(" ", "&#160;") or "&#160;", styles["code"]) for x in code_rows]
            story.extend(boxed(styled))
            lines = rest[end + 1:]
            continue
        heading = HEADING.match(first)
        if heading:
            story.append(para(heading[2], styles["h3" if len(heading[1]) == 3 else "h4"]))
            lines = rest
            continue
        if first.lstrip().startswith("|") and rest and TABLE_DIVIDER.fullmatch(rest[0]):
            table_rows = [first]
            lines = rest[1:]
            while lines and lines[0].lstrip().startswith("|"):
                table_rows.append(lines[0])
                lines = lines[1:]
            story.extend([markdown_rows(table_rows, styles), Spacer(1, 11)])
            continue
        if first.startswith("> "):
            story.extend(boxed(para(first[2:], styles["quote"])))
            lines = rest
            continue
        bullet = BULLET.match(first)
        if bullet:
            mark = "•" if bullet[1] in {"-", "*"} else bullet[1]
            story.append(para(bullet[2], styles["bullet"], mark))
            lines = rest
            continue
        lines = rest
        paragraph = [first]
        while lines and lines[0].strip() and not (
            HEADING.match(lines[0]) or BULLET.match(lines[0]) or lines[0].lstrip().startswith(("```", "|", "> "))
        ):
            paragraph.append(lines[0].strip())
            lines = lines[1:]
        story.append(para(" ".join(paragraph), styles["body"]))
    return story


def add_cover(story, parsed, styles, chapter_pages, toc_title, label):
    _, short_title, subtitle, introduction, chapters = parsed
    story.extend([para(label, styles["label"]), para("G5", styles["number"]), para(short_title, styles["title"])])
    if subtitle:
        cover_subtitle = para(subtitle, styles["subtitle"])
        _, subtitle_height = cover_subtitle.wrap(CONTENT, H)
        if subtitle_height > styles["subtitle"].leading and " · " in subtitle:
            cover_subtitle = para(subtitle.replace(" · ", "<br>", 1), styles["subtitle"])
        story.append(cover_subtitle)
    story.extend(para(p, styles["body"]) for p in introduction)
    story.append(para(toc_title, styles["contents"]))
    records = []
    for ch in chapters:
        key = ch["key"]
        page = chapter_pages.get(key)
        title = inline(ch["title"], styles["toc_text"])
        if page:
            title = f'<link href="#{key}">{title}</link>'
        page_text = f'<link href="#{key}">{page}</link>' if page else "00"
        records.append([para(ch["number"], styles["toc_number"]), Paragraph(title, styles["toc_text"]),
                        Paragraph(page_text, styles["toc_page"])])
    table = Table(records, colWidths=[30, CONTENT - 59, 29], style=TableStyle([
        ("LEFTPADDING", (0, 0), (-1, -1), 0), ("RIGHTPADDING", (0, 0), (-1, -1), 0),
        ("TOPPADDING", (0, 0), (-1, -1), 4.5), ("BOTTOMPADDING", (0, 0), (-1, -1), 4.5),
        ("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (1, 0), (-1, -1), .55, RULE),
    ]), hAlign="LEFT")
    story.extend([table, PageBreak()])


class Manual(BaseDocTemplate):
    def __init__(self, stream, *, full_title, locale, fontface, boldface, page_total):
        super().__init__(stream, pagesize=A4, title=full_title, author="Halo Custom Edition Restored",
                         subject="Chimera Restored r220", pageCompression=1, lang=locale[4],
                         initialFontName=fontface)
        self.locale = locale
        self.fontface = fontface
        self.boldface = boldface
        self.page_total = page_total
        self.chapter_pages = {}
        self.canvas = None
        self.addPageTemplates(PageTemplate("A4",
            frames=[Frame(MARGIN, 50, CONTENT, H - 118, leftPadding=0, rightPadding=0,
                          topPadding=4, bottomPadding=0)], onPage=self.decorate))

    def decorate(self, canvas, doc):
        canvas.saveState()
        canvas.setStrokeColor(TEAL)
        canvas.setLineWidth(2.7)
        canvas.line(MARGIN, H - 37, MARGIN + 24, H - 37)
        canvas.setFont(self.boldface, 8.7)
        canvas.setFillColor(NAVY)
        canvas.drawString(MARGIN + 34, H - 40, "HALO CUSTOM EDITION")
        canvas.setFont(self.fontface, 8.1)
        canvas.drawRightString(W - MARGIN, H - 40, self.locale[1])
        canvas.setStrokeColor(RULE)
        canvas.setLineWidth(.55)
        canvas.line(MARGIN, H - 51.5, W - MARGIN, H - 51.5)
        canvas.line(MARGIN, 43.5, W - MARGIN, 43.5)
        canvas.drawString(MARGIN, 30, "G5 · " + self.locale[0])
        canvas.drawRightString(W - MARGIN, 30, f"{doc.page} / {self.page_total or 1}")
        canvas.restoreState()

    def afterFlowable(self, flowable):
        chapter = getattr(flowable, "g5_chapter", None)
        if chapter:
            key = chapter["key"]
            self.chapter_pages[key] = self.page
            self.canv.bookmarkPage(key)
            label = " ".join(x for x in (chapter["number"], chapter["title"]) if x)
            self.canv.addOutlineEntry(label, key, level=0, closed=False)


def make_pdf(path, tag):
    locale = LOCALES[tag]
    parsed = parse_document(path)
    styles = styles_for(tag)
    full_title, short_title, _, _, chapters = parsed
    md = path.read_text(encoding="utf-8-sig")
    coverage = (pdfmetrics.getFont(styles["body"].fontName).face.charToGlyph.keys()
                | pdfmetrics.getFont("G5_Fallback").face.charToGlyph.keys())
    for toc_or_content in (full_title, locale[1], locale[2], locale[3], md):
        cleaned = re.sub(r"[\r\n\t]", "", toc_or_content)
        missing = {c for c in cleaned if ord(c) not in coverage}
        if missing:
            raise AssertionError(f"{tag}: unmapped text glyphs {sorted(missing)}")

    def build(chapter_pages, total):
        buffer = io.BytesIO()
        doc = Manual(buffer, full_title=full_title, locale=locale, fontface=styles["body"].fontName,
                     boldface=styles["title"].fontName, page_total=total)
        contents = []
        add_cover(contents, parsed, styles, chapter_pages, locale[3], locale[2])
        for i, chapter in enumerate(chapters):
            if i:
                contents.append(PageBreak())
            contents.extend([chapter_heading(chapter, styles), Spacer(1, 12)])
            section = chapter_flowables(chapter["lines"], styles)
            if chapter["number"] == "04":
                # Slightly tighten the longest chapter when the translation would
                # otherwise leave a two-line continuation before the next chapter.
                section = [KeepInFrame(CONTENT, H - 118, section, mode="shrink")]
            contents.extend(section)
        doc.build(contents)
        return buffer.getvalue(), doc.chapter_pages

    first, chapter_pages = build({}, 0)
    count = len(PdfReader(io.BytesIO(first)).pages)
    final, final_pages = build(chapter_pages, count)
    if final_pages != chapter_pages:
        raise AssertionError(f"{tag}: contents changed pagination")
    reader = PdfReader(io.BytesIO(final))
    assert len(reader.pages) == count and reader.metadata.title == full_title
    assert str(reader.trailer["/Root"].get("/Lang")) == locale[4]
    assert len(reader.outline) == len(chapters)
    links = [a.get_object() for a in reader.pages[0].get("/Annots", [])]
    assert len(links) == len(chapters) * 2
    assert all(a.get("/Subtype") == "/Link" and "/Dest" in a for a in links)
    toc_destinations = {a["/Dest"][0].idnum for a in links if a.get("/Subtype") == "/Link" and "/Dest" in a}
    for outline, chapter in zip(reader.outline, chapters):
        page = final_pages[chapter["key"]]
        assert reader.get_destination_page_number(outline) == page - 1
        assert reader.pages[page - 1].indirect_reference.idnum in toc_destinations
        assert normalized(chapter["title"]) in normalized(reader.pages[page - 1].extract_text())
    for page in reader.pages:
        content = page.extract_text()
        assert "HALO CUSTOM EDITION" in content and "\ufffd" not in content and "\x00" not in content, (tag, page.page_number + 1)
        assert normalized(str(page.page_number + 1) + " / " + str(count)) in normalized(content)
        assert len(normalized(content)) > 65
    short_title = re.sub(r'[:<>|?*"/\\]', " - ", short_title)
    short_title = " ".join(short_title.split())
    name = f"Halo Custom Edition - G5 - {short_title} - {locale[0]}.pdf"
    out = HERE / "g5-pdfs" / locale[0] / name
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(final)
    # Reopen the bytes on disk rather than relying solely on the in-memory pass.
    assert len(PdfReader(out).pages) == count
    return {"language": locale[0], "source_language": tag, "pdf": str(out), "source": str(path),
            "title": full_title, "pages": count, "links": len(links), "outline_entries": len(chapters),
            "chapter_pages": chapter_pages, "sha256": sha256(final).hexdigest(),
            "source_sha256": sha256(path.read_bytes()).hexdigest()}


def main():
    global HERE, FONT_DIR, SOURCE_DIR, POPPLER
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--languages", nargs="+", choices=list(LOCALES), default=list(LOCALES))
    parser.add_argument("--render", action="store_true", help="Render every page with bundled Poppler for review.")
    parser.add_argument("--sources", type=Path, default=SOURCE_DIR, help="Directory with the eight supplied Markdown sources.")
    parser.add_argument("--output", type=Path, default=HERE / "build", help="Generated PDFs, manifest and optional page images.")
    parser.add_argument("--font-dir", type=Path, default=FONT_DIR, help="Directory containing the documented font prerequisites.")
    parser.add_argument("--poppler", default="pdftoppm", help="Path to pdftoppm; required only with --render.")
    args = parser.parse_args()
    SOURCE_DIR=args.sources.resolve();HERE=args.output.resolve();FONT_DIR=args.font_dir.resolve();POPPLER=args.poppler
    HERE.mkdir(parents=True,exist_ok=True)
    results = []
    for tag in args.languages:
        src = SOURCE_DIR / f"G5_Halo_{tag}.md"
        result = make_pdf(src, tag)
        if args.render:
            render_dir = HERE / "visual-review" / result["language"]
            render_dir.mkdir(parents=True, exist_ok=True)
            subprocess.run([POPPLER, "-png", "-r", "94", result["pdf"], str(render_dir / "g5")], check=True)
            digits = len(str(result["pages"]))
            expected = (render_dir / f"g5-{i:0{digits}}.png" for i in range(1, result["pages"] + 1))
            result["rendered_count"] = sum(page.is_file() for page in expected)
            assert result["rendered_count"] == result["pages"]
        results.append(result)
        print(f'{result["language"]}: {result["pages"]} pages, {result["outline_entries"]} bookmarks, '
              f'{result["links"]} contents links, SHA-256 {result["sha256"][:12]}', flush=True)
    label = "manifest.json" if set(args.languages) == set(LOCALES) else "manifest-sample.json"
    (HERE / label).write_text(json.dumps(results, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
