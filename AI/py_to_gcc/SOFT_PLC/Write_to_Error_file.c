/*
 * Write_to_Error_file.c
 * Log messages to Error.txt (append until 4096 bytes, then truncate).
 *
 * Ported from Write_to_Error_file.py to C for Linux / Debian.
 * Named with the original capitalisation to mirror the Python module.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>

#include "Write_to_Error_file.h"

#define LOG_FILE_NAME       "Error.txt"
#define MAX_FILE_SIZE_BYTES 4096

/*
 * time.strftime("%d-%b-%Y %H:%M:%S") -> "15-Dec-2026 16:18:00"
 */
static void format_timestamp(char *out, size_t out_len)
{
    time_t now = time(NULL);
    struct tm tmv;
    localtime_r(&now, &tmv);
    strftime(out, out_len, "%d-%b-%Y %H:%M:%S", &tmv);
}

void write_to_error_file(const char *text)
{
    /* Python: text = str(str(text) + ' ' + strftime(...)) */
    char timestamp[32];
    format_timestamp(timestamp, sizeof(timestamp));

    char line[1024];
    snprintf(line, sizeof(line), "%s %s", text != NULL ? text : "", timestamp);

    /* Get file size in bytes (0 if it does not exist). */
    struct stat st;
    long file_size_bytes = (stat(LOG_FILE_NAME, &st) == 0) ? (long)st.st_size : 0L;

    const char *mode = (file_size_bytes < MAX_FILE_SIZE_BYTES) ? "a" : "w";

    FILE *f = fopen(LOG_FILE_NAME, mode);
    printf("%s\n", line);
    if (f != NULL) {
        fprintf(f, "%s\n", line);
        fclose(f);
    }
}

/* ---- unit test ---- */

#ifdef SOFT_PLC_ERROR_FILE_UNIT_TEST
int main(void)
{
    write_to_error_file("Unit test for error file");
    return 0;
}
#endif /* SOFT_PLC_ERROR_FILE_UNIT_TEST */