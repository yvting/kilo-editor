#include <stdlib.h>
#include <stdio.h>
#include <errno.h>

#include "terminal.h"

void die(const char *s)
{
    write_stdout(CSI "2J", 4);
    write_stdout(CSI "H", 3);
	
    perror(s);
    exit(1);
}

//////////////////// I/O Operations ////////////////////

#if defined(_WIN32) || defined(_WIN64)

#include <windows.h>
#include <conio.h>

ssize_t write_stdout(const void *buf, size_t nbytes)
{

    HANDLE hdl = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hdl == INVALID_HANDLE_VALUE)
        die("write_stdout: Invalid handle value");

    DWORD wlen = 0;
    if (!WriteConsole(hdl, buf, nbytes, &wlen, NULL))
        return -1;

    return wlen;
}

ssize_t read_stdin(void *buf, size_t nbytes)
{
    size_t i;
    char *buffer = buf;

    for (i = 0; i < nbytes; i++) {
        if (!_kbhit())
            break;
        buffer[i] = _getch();
    }

    return i;
}

#elif defined(__linux__) || defined(__CYGWIN__)

#include <unistd.h>

ssize_t write_stdout(const void *buf, size_t nbytes)
{
    return write(STDOUT_FILENO, buf, nbytes);
}

ssize_t read_stdin(void *buf, size_t nbytes)
{
    return read(STDIN_FILENO, buf, nbytes);
}

#endif
	

//////////////////// Enable and Disable Rawmode ////////////////////

#if defined(_WIN32) || defined(_WIN64)

static DWORD orig_out_mode;
static DWORD orig_in_mode;

void disable_raw_mode(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    SetConsoleMode(hOut, orig_out_mode);
    SetConsoleMode(hIn, orig_in_mode);
}

void enable_raw_mode(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    DWORD out_mode = 0;
    DWORD in_mode = 0;

    if (hOut == INVALID_HANDLE_VALUE)
        die("Cannot get standard output handle");
    if (hIn == INVALID_HANDLE_VALUE)
        die("Cannot get standard input handle");
	
    if (!GetConsoleMode(hOut, &out_mode))
        die("Failed to get console output mode");
    if (!GetConsoleMode(hIn, &in_mode))
        die("Failed to get console input mode");
	
    orig_in_mode = in_mode;
    orig_out_mode = out_mode;
    atexit(disable_raw_mode);
    out_mode |=
        ENABLE_PROCESSED_OUTPUT |
        ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    if (!SetConsoleMode(hOut, out_mode))
        die("Failed to set console output mode");

    in_mode |= ENABLE_VIRTUAL_TERMINAL_INPUT;
    if (!SetConsoleMode(hIn, in_mode))
        die("Failed to set console input mode");

    // Enable the cursor keys application mode
    /* write_stdout(CSI "?1l", 5); */
    // Enable the keypad application mode
    /* write_stdout(ESC "=", 2); */
	
    /* write_stdout(CIS "4h", 4); */
	
}

#elif defined(__linux__) || defined(__CYGWIN__)

#include <sys/ioctl.h>
#include <termios.h>

static struct termios orig_termios;

void disable_raw_mode(void)
{
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios) == -1)
        die("tcsetattr in diable_raw_mode");
}

void enable_raw_mode(void)
{
    struct termios raw;

    if (tcgetattr(STDIN_FILENO, &raw) == -1)
        die("tcgetattr in enable_raw_mode");
    orig_termios = raw;
    atexit(disable_raw_mode);

    raw.c_iflag &= ~(BRKINT | INPCK | ISTRIP | ICRNL | IXON);
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_lflag &= ~(ECHO | ICANON | ISIG | IEXTEN);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 1;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1)
        die("tcsetattr in enable_raw_mode");
}

#endif


//////////////////// Terminal ////////////////////

int editor_read_key(void)
{
    int nread;
    char c;

    while ((nread = read_stdin(&c, 1)) != 1) {
        if (nread == -1 && errno != EAGAIN)
            die ("read failed in editor_read_key");
    }

    if (c == ESC) {
        char seq[3];

        if (read_stdin(&seq[0], 1) != 1)
            return ESC;
        if (read_stdin(&seq[1], 1) != 1)
            return ESC;

        if (seq[0] == '[') {
            if (seq[1] >= '0' && seq[1] <= '9') {
                if (read_stdin(&seq[2], 1) != 1)
                    return ESC;
                if (seq[2] == '~') {
                    switch (seq[1]) {
                    case '1':
                    case '7': return HOME_KEY;
                    case '4':
                    case '8': return END_KEY;
                    case '5': return PAGE_UP;
                    case '6': return PAGE_DOWN;
                    case '3': return DEL_KEY;
                    }
                }
            } else {
                switch (seq[1]) {
                case 'A': return ARROW_UP;
                case 'B': return ARROW_DOWN;
                case 'C': return ARROW_RIGHT;
                case 'D': return ARROW_LEFT;
                case 'H': return HOME_KEY;
                case 'F': return END_KEY;
                }
            }
        } else if (seq[0] == 'O') {
            switch (seq[1]) {
            case 'A': return ARROW_UP;
            case 'B': return ARROW_DOWN;
            case 'C': return ARROW_RIGHT;
            case 'D': return ARROW_LEFT;
            case 'H': return HOME_KEY;
            case 'F': return END_KEY;
            }
        }

        return ESC;
    } else {
        return c;
    }
}

int get_cursor_position(int *rows, int *cols)
{
    char buf[32];
    unsigned int i;
	
    if (write_stdout(CSI "6n", 4) != 4)
        return -1;
	
    for (i = 0; i < sizeof(buf) - 1; i++) {
        if (read_stdin(&buf[i], 1) != 1)
            break;
        if (buf[i] == 'R') break;
    }
    buf[i] = '\0';

    if (buf[0] != ESC || buf[1] != '[')
        return -1;
    if (sscanf(buf+2, "%d;%d", rows, cols) != 2)
        return -1;

    return 0;
}

int get_window_size(int *rows, int *cols)
{
#if defined(__linux__) || defined(__CYGWIN__)
    struct winsize ws;
	
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != -1 && ws.ws_col != 0) {
        *cols = ws.ws_col;
        *rows = ws.ws_row;
        return 0;
    }
#endif	

    if (write_stdout(CSI "999C" CSI "999B", 12) != 12)
        return -1;

    return get_cursor_position(rows, cols);
}
