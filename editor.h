#ifndef __EDITOR_H__
#define __EDITOR_H__

/*
 * Core functionality of the editor
 */
#include <time.h>

//////////////////// Defines ////////////////////

#define KILO_VERSION    "0.0.1"
#define KILO_TAB_STOP   4
#define KILO_QUIT_TIMES 1

enum EDITOR_HIGHLIGHT {
    HL_NORMAL = 0,
    HL_DEC_NUMBER,
    HL_HEX_NUMBER,
    HL_MATCH,
    HL_STRING,
    HL_COMMENT,
    HL_MLCOMMENT,
    HL_KEYWORD1,
    HL_KEYWORD2
};

#define HL_HIGHLIGHT_NUMBERS (1 << 0)
#define HL_HIGHLIGHT_STRINGS (1 << 1)
	

//////////////////// Data ////////////////////

typedef struct editor_syntax_t {
    char *file_type;
    char **file_match;
    char *singleline_comment_start;
    char *multiline_comment_start;
    char *multiline_comment_end;
    char **keywords;
    int flags;
} editor_syntax;

typedef struct erow_t {
    int idx;
    int size;
    int rsize;
    char *chars;
    char *render;
    int hl_open_comment;
    unsigned char *highlight;
} erow;

typedef struct {
    int cx, cy;
    int rx;
    int rowoff;
    int coloff;
    int screenrows;
    int screencols;
    int numrows;
    int dirty;

    // Info for finding
    int last_match_rx;
    int last_match_cy;	
    int last_match_len;
    int find_direction;
    int rx_scroll_addendum;
	
    erow *rows;
    char *filename;
    char statusmsg[80];
    time_t statusmsg_time;

    editor_syntax *syntax;
} editor_config;


//////////////////// File I/O ////////////////////

void editor_open(editor_config *E, const char *filename);


//////////////////// Output ////////////////////

void editor_refresh_screen(editor_config *E);
void editor_set_status_msg(editor_config *E, const char *fmt, ...);


//////////////////// Input ////////////////////

void editor_process_keypress(editor_config *E);


//////////////////// Init ////////////////////

void editor_init(editor_config *E);

#endif
