"""Apply the reviewed RAR4 stored-entry CRC fix to pinned libarchive 3.8.11."""
import hashlib
import pathlib
import sys
path=pathlib.Path(sys.argv[1])/'libarchive/archive_read_support_format_rar.c'
old='''  if (rar->entry_eof || rar->offset_seek >= rar->unp_size) {
    *size = 0;
'''
new='''  if (rar->entry_eof || rar->offset_seek >= rar->unp_size) {
    /* Chimera Restored: sequential stored reads advance offset_seek to the
     * end before read_data_stored gets its final CRC-checking invocation.
     * Do not let that early EOF accept corrupt stored RAR4 members. */
    if (!rar->entry_eof && rar->compression_method == COMPRESS_METHOD_STORE &&
        rar->bytes_remaining == 0 &&
        !(rar->main_flags & MHD_VOLUME && rar->file_flags & FHD_SPLIT_AFTER) &&
        rar->file_crc != rar->crc_calculated) {
      archive_set_error(&a->archive, ARCHIVE_ERRNO_FILE_FORMAT,
                        "File CRC error");
      return (ARCHIVE_FAILED);
    }
    *size = 0;
'''
content=path.read_text(encoding='utf-8')
before=hashlib.sha256(path.read_bytes()).hexdigest()
if content.count(old)==1:
    path.write_text(content.replace(old,new),encoding='utf-8',newline='\n')
elif content.count(new)!=1:
    raise RuntimeError('Pinned libarchive RAR4 CRC patch anchor mismatch')
print('libarchive RAR4 stored CRC fix:',before,'->',hashlib.sha256(path.read_bytes()).hexdigest())

path=pathlib.Path(sys.argv[1])/'libarchive/archive_read_support_format_rar5.c'
content=path.read_text(encoding='utf-8')
replacements=[
    ('uint32_t stored_crc32;','uint32_t stored_crc32;\n\tchar has_crc32; /* Zero is also a valid stored CRC value. */'),
    ('rar5->file.stored_crc32 = crc;','rar5->file.stored_crc32 = crc;\n\t\trar5->file.has_crc32 = 1;'),
    ('if(rar5->file.stored_crc32 > 0)','if(rar5->file.has_crc32)'),
    ('if(to_read == 0) {\n\t\treturn ARCHIVE_EOF;','if(to_read == 0) {\n\t\tint result = verify_global_checksums(a);\n\t\treturn result == ARCHIVE_OK ? ARCHIVE_EOF : result;'),
    ('*offset = rar5->cstate.last_write_ptr;\n\t\treturn ARCHIVE_EOF;',
     '*offset = (rar5->file.service > 0 || rar5->cstate.method == 0) ?\n\t\t\t    rar5->cstate.last_unstore_ptr : rar5->cstate.last_write_ptr;\n\t\treturn ARCHIVE_EOF;'),
    ('rar5->cstate.last_write_ptr == rar5->file.unpacked_size)',
     '((rar5->file.service > 0 || rar5->cstate.method == 0) ?\n\t\t\t    rar5->cstate.last_unstore_ptr : rar5->cstate.last_write_ptr) == rar5->file.unpacked_size)'),
]
before=hashlib.sha256(path.read_bytes()).hexdigest()
for old,new in replacements:
    expected=2 if old=='if(rar5->file.stored_crc32 > 0)' else 1
    if content.count(new)==expected:continue
    if content.count(old)==expected:content=content.replace(old,new)
    else:raise RuntimeError('Pinned libarchive RAR5 CRC patch anchor mismatch: '+old)
path.write_text(content,encoding='utf-8',newline='\n')
print('libarchive RAR5 stored CRC fix:',before,'->',hashlib.sha256(path.read_bytes()).hexdigest())
