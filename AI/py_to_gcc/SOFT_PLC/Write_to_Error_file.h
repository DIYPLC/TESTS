/*
 * error_file.h
 * Log messages to Error.txt (append until 4096 bytes, then truncate).
 *
 * Ported from Write_to_Error_file.py to C for Linux / Debian.
 */

#ifndef SOFT_PLC_ERROR_FILE_H
#define SOFT_PLC_ERROR_FILE_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Write `text` + wall-clock timestamp to "Error.txt".
 * Appends while the file is under max_file_size_bytes (4096),
 * otherwise truncates (mode 'w') first. Also prints to stdout.
 */
void write_to_error_file(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* SOFT_PLC_ERROR_FILE_H */