G5 MANUAL GENERATION KIT
========================

This folder is independent of the development workspace. Move or copy it as a
whole. The eight supplied Markdown files are the final 25 November 2026 G5
sources. build_g5.py writes only to the output directory you choose.

Prerequisites
-------------
Python 3 and the reportlab and pypdf libraries are required. The exact versions
used for the published PDFs are recorded in prerequisites.json. Poppler's
pdftoppm is optional and is used only for --render. Nothing installs packages.

The following fonts are prerequisites, not redistributed assets:
- Segoe UI: segoeui.ttf, segoeuib.ttf (IT/EN/DE/ES/FR and symbol fallback).
- Yu Gothic: YuGothR.ttc, YuGothB.ttc (JP).
- Malgun Gothic: malgun.ttf, malgunbd.ttf (KR).
- Microsoft JhengHei: msjh.ttc, msjhbd.ttc (TW).
- Consolas: consola.ttf (code, console commands and file names).

Use legally available copies from your own Windows installation. Font hashes
used in the published edition are recorded in prerequisites.json; the files
themselves are not included here. Collection index 0 is used for TTC files.
Other font versions may change line wrapping or pagination. The default font
directory is C:/Windows/Fonts; --font-dir can point to another font directory.

Build all eight languages
------------------------
python build_g5.py --output build

Build English only, render every page for inspection
----------------------------------------------------
python build_g5.py --languages EN --output preview --render

Build with explicit font and Poppler locations
--------------------------------------------
python build_g5.py --font-dir "path/to/fonts" --output build --render --poppler "path/to/pdftoppm"

Optional --sources selects a different Markdown directory. Language tags are
IT EN DE ES FR JA KO ZH-TW; PDF publication tags are IT EN DE ES FR JP KR TW.
Output includes embedded TrueType fonts, clickable contents, PDF outlines,
language metadata and a manifest. The generator checks missing glyphs,
navigation destinations, page totals and extracted text automatically.

Verify the output visually after any edit. The published documents contain
11 A4 pages and 10 chapters each. PDF timestamps and document identifiers can
change between builds; compare rendered pages and extracted text as well as
the published SHA-256 values. Bit-for-bit PDF reproduction is not promised.

The earlier source-preparation and archive-audit scripts are not needed to
build this kit. No game files, fonts, proprietary maps or executables belong
in this source kit.
