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

#define MARK '\x01'         /* asks the thread to say when it has got this far */

static HANDLE s_from, s_in, s_to, s_marked;

static void put(const char *p, DWORD n)
{
    DWORD done;
    for (; n; p += done, n -= done)
        if (!WriteFile(s_to, p, n, &done, NULL) || !done)
            return;
}

static DWORD WINAPI pump(LPVOID unused)
{
    static char buf[65536];
    DWORD n, at, from;
    (void)unused;
    while (ReadFile(s_from, buf, sizeof buf, &n, NULL)) {
        for (at = from = 0; at < n; at++)
            if (buf[at] == MARK) {
                put(buf + from, at - from);
                from = at + 1;
                SetEvent(s_marked);
            }
        put(buf + from, n - from);
    }
    return 0;
}

/* Waits for the log to be out, half a second at most. Nobody but the thread may touch the
 * reading end, not even with PeekNamedPipe: Windows lets one caller at a time use it, and the
 * thread sleeps in there. That hung the game when it was told to quit. */
void log_pump_flush(void)
{
    static const char mark = MARK;
    DWORD n;
    if (!s_from)
        return;
    ResetEvent(s_marked);
    if (WriteFile(s_in, &mark, 1, &n, NULL))
        WaitForSingleObject(s_marked, 500);
}

/* The real place, for a program this one starts: it can have it, the pipe ends with us. */
HANDLE log_pump_target(void)
{
    HANDLE h = NULL;
    if (s_from && DuplicateHandle(GetCurrentProcess(), s_to, GetCurrentProcess(), &h, 0, TRUE, DUPLICATE_SAME_ACCESS))
        return h;
    return GetStdHandle(STD_ERROR_HANDLE);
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
    s_marked = CreateEventA(NULL, FALSE, FALSE, NULL);
    s_from = (HANDLE)_get_osfhandle(fd[0]);
    t = CreateThread(NULL, 0, pump, NULL, 0, NULL);
    if (!t || _dup2(fd[1], _fileno(stderr))) {
        s_from = NULL;
        return;
    }
    s_in = (HANDLE)_get_osfhandle(_fileno(stderr));
    CloseHandle(t);
    _close(fd[1]);
    atexit(log_pump_flush);
}
