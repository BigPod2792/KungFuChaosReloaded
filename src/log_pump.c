/* The log, written by a thread of its own.
 *
 * One line to a file can take 13 ms here, whatever it says. On the thread that keeps
 * the 60 Hz clock, or the one that draws, that is a dropped picture. So stderr becomes a
 * pipe, which takes microseconds, and this thread carries what arrives to the real place.
 * What is still in the pipe is lost if the process is ended from outside, so whoever
 * ends it on purpose, and the crash report, call log_pump_flush first.
 *
 * RECOMP_LOG_DIRECT=1: the old way, for hunting something that kills the process. */
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>

static HANDLE s_from, s_to;
static volatile LONG s_writing;

static DWORD WINAPI pump(LPVOID unused)
{
    static char buf[65536];
    DWORD n, done, at;
    (void)unused;
    /* Peek first, so that s_writing is up before the pipe is empty. */
    for (;;) {
        InterlockedExchange(&s_writing, 0);
        if (!ReadFile(s_from, buf, 0, &n, NULL))    /* waits for something to be there */
            return 0;
        InterlockedExchange(&s_writing, 1);
        if (!PeekNamedPipe(s_from, NULL, 0, NULL, &n, NULL))
            return 0;
        if (!n) {
            Sleep(1);
            continue;
        }
        if (!ReadFile(s_from, buf, n < sizeof buf ? n : sizeof buf, &n, NULL))
            return 0;
        for (at = 0; at < n; at += done)
            if (!WriteFile(s_to, buf + at, n - at, &done, NULL) || !done)
                break;
    }
}

/* Waits for the log to be out, half a second at most. */
void log_pump_flush(void)
{
    int i;
    DWORD n;
    for (i = 0; s_from && i < 500; i++) {
        if (PeekNamedPipe(s_from, NULL, 0, NULL, &n, NULL) && !n && !s_writing)
            return;
        Sleep(1);
    }
}

void log_pump_start(void)
{
    const char *e = getenv("RECOMP_LOG_DIRECT");
    int fd[2];
    HANDLE real = (HANDLE)_get_osfhandle(_fileno(stderr)), t;

    if ((e && *e == '1') || _fileno(stderr) < 0 || real == INVALID_HANDLE_VALUE || GetFileType(real) == FILE_TYPE_CHAR)
        return;
    if (!DuplicateHandle(GetCurrentProcess(), real, GetCurrentProcess(), &s_to, 0, FALSE, DUPLICATE_SAME_ACCESS)
        || _pipe(fd, 1 << 20, _O_TEXT | _O_NOINHERIT))
        return;
    s_from = (HANDLE)_get_osfhandle(fd[0]);
    t = CreateThread(NULL, 0, pump, NULL, 0, NULL);
    if (!t || _dup2(fd[1], _fileno(stderr))) {
        s_from = NULL;
        return;
    }
    CloseHandle(t);
    _close(fd[1]);
    atexit(log_pump_flush);
}
