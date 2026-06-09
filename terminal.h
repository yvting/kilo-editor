#ifndef __TERMINAL_H__
#define __TERMINAL_H__

/*
 * Implements the terminal related functions  
 */
#include <stddef.h>

//////////////////// Platform Dependency ////////////////////
#if defined(_WIN64) || defined(_WIN32)

#include <basetsd.h>
typedef SSIZE_T ssize_t;

#elif defined(__linux__) || defined (__CYGWIN__)

#include <sys/types.h>

#endif


//////////////////// I/O Operations ////////////////////
	
ssize_t write_stdout(const void *buf, size_t nbytes);
ssize_t read_stdin(void *buf, size_t nbytes);


//////////////////// Defines ////////////////////

#define CTRL_KEY(k)  ((k) & 0x1F)
#define ESC     '\x1b'
#define CSI     "\x1b["


//////////////////// Data ////////////////////

enum editor_key {
    BACKSPACE = 127,
    ARROW_LEFT = 1000,
    ARROW_RIGHT,
    ARROW_UP,
    ARROW_DOWN,
    PAGE_UP,
    PAGE_DOWN,
    HOME_KEY,
    END_KEY,
    DEL_KEY
};

//////////////////// Utilities ////////////////////

void die(const char *s);


//////////////////// Terminal ////////////////////

void enable_raw_mode(void);
int editor_read_key(void);
int get_cursor_position(int *rows, int *cols);
int get_window_size(int *rows, int *cols);

#endif
