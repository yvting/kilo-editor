#define _DEFAULT_SOURCE
#define _BSD_SOURCE
#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdarg.h>
#include <assert.h>
#include <errno.h>

#include "append_buf.h"
#include "terminal.h"
#include "editor.h"

//////////////////// Platform Dependency ////////////////////
#if defined(_WIN64) || defined(_WIN32)

#define MINIMUM_BUFFER_SIZE 128

ssize_t getline(char **lineptr, size_t *n, FILE *stream) {
    size_t pos;
    int c;

    if (lineptr == NULL || stream == NULL || n == NULL) {
        errno = EINVAL;
        return -1;
    }

    c = getc(stream);
    if (c == EOF) {
        return -1;
    }

    if (*lineptr == NULL) {
        *lineptr = malloc(MINIMUM_BUFFER_SIZE);
        if (*lineptr == NULL) {
            return -1;
        }
        *n = MINIMUM_BUFFER_SIZE;
    }

    pos = 0;
    while(c != EOF) {
        if (pos + 1 >= *n) {
            size_t new_size = *n + (*n >> 2);

            // have some reasonable minimum
            if (new_size < MINIMUM_BUFFER_SIZE) {
                new_size = MINIMUM_BUFFER_SIZE;
            }
            
            // size_t wraparound
            if (new_size <= *n) {
                errno = ENOMEM;
                return -1;
            }

            // Note you might also want to check that PTRDIFF_MAX
            // is not exceeded!

            char *new_ptr = realloc(*lineptr, new_size);
            if (new_ptr == NULL) {
                return -1;
            }
            *n = new_size;
            *lineptr = new_ptr;
        }

        ((unsigned char *)(*lineptr))[pos ++] = c;
        if (c == '\n') {
            break;
        }
        c = getc(stream);
    }

    (*lineptr)[pos] = '\0';
    
    // if an IO error occurred, return -1
    if (c == EOF && !feof(stream)) {
        return -1;
    }

    // otherwise we successfully read until the end-of-file
    // or the delimiter
    return pos;
}

#endif


//////////////////// Macros ////////////////////
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define MIN(a,b) ((a) < (b) ? (a) : (b))


//////////////////// Prototypes ////////////////////

void editor_move_cursor(editor_config *E, int key);
char *editor_prompt(
    editor_config *E, char *prompt,
    void (*callback)(editor_config *E, char *query, int key));


//////////////////// File Types ////////////////////

char *C_HL_extensions[] = { ".c", ".cpp", ".h", NULL };
char *C_HL_keywords[] = {
  "switch", "if", "while", "for", "break", "continue", "return", "else",
  "struct", "union", "typedef", "static", "enum", "class", "case",
  "#include", "#define", "#ifndef", "#endif",
  
  "int|", "long|", "double|", "float|", "char|", "unsigned|", "signed|",
  "void|", "const|", NULL
};

char *TEX_HL_extensions[] = { ".tex", NULL };

editor_syntax HLDB[] = {
    {
        .file_type = "c",
        .file_match = C_HL_extensions,
        .singleline_comment_start = "//",
        .multiline_comment_start = "/*",
        .multiline_comment_end = "*/",
        .keywords = C_HL_keywords,
        .flags = HL_HIGHLIGHT_NUMBERS | HL_HIGHLIGHT_STRINGS
    },
    {
        .file_type = "tex",
        .file_match = TEX_HL_extensions,
        .singleline_comment_start = "%",
        .multiline_comment_start = "",
        .multiline_comment_end = "",
        .keywords = (char *[]){NULL},
        .flags = 0
    }
};

#define HLDB_ENTRIES ((int)(sizeof(HLDB) / sizeof(HLDB[0])))


//////////////////// Syntax Highlighting ////////////////////

bool is_separator(int c)
{
    return
        isspace(c) ||
        c == '\0' ||
        strchr(",.()+-/*=~%<>[];", c) != NULL;
}

void editor_highlight_matched_word(editor_config *E, erow *row)
{
    erow *last_match_row = NULL;
    if (E->last_match_cy >= 0)
        last_match_row = &E->rows[E->last_match_cy];
    if (last_match_row != NULL && row == last_match_row) {
        memset(&row->highlight[E->last_match_rx], HL_MATCH, E->last_match_len);
    }	
}

void editor_update_syntax(editor_config *E, erow *row)
{
    row->highlight = realloc(row->highlight, row->rsize);
    memset(row->highlight, HL_NORMAL, row->rsize);

    int i = 0;
    bool found_dec_point = false;
    int in_string = 0;
    int in_comment = (row->idx > 0 && E->rows[row->idx - 1].hl_open_comment);

    char *scs = E->syntax ? E->syntax->singleline_comment_start : NULL;
    char *mcs = E->syntax ? E->syntax->multiline_comment_start : NULL;
    char *mce = E->syntax ? E->syntax->multiline_comment_end : NULL;
    int scs_len = scs ? strlen(scs) : 0;
    int mcs_len = mcs ? strlen(mcs) : 0;
    int mce_len = mce ? strlen(mce) : 0;

    char **keywords = E->syntax ? E->syntax->keywords : NULL;
	
    while (i < row->rsize) {
        char c = row->render[i];
        bool prev_sep;
		
        ////////// Highlight Multi-line Comments //////////
        if (mcs_len && mce_len && !in_string) {
            if (in_comment) {
                if (!strncmp(row->render + i, mce, mce_len)) {
                    memset(row->highlight + i, HL_MLCOMMENT, mce_len);
                    i += mce_len;
                    in_comment = 0;
                } else {
                    row->highlight[i] = HL_COMMENT;
                    i++;
                }
                continue;
            }

            if (!strncmp(row->render + i, mcs, mcs_len)) {
                memset(row->highlight + i, HL_MLCOMMENT, mcs_len);
                i += mcs_len;
                in_comment = 1;
                continue;
            }
        }

        ////////// Highlight Single-line Comments //////////
        if (scs_len && !in_string) {
            if (!strncmp(row->render + i, scs, scs_len)) {
                memset(row->highlight + i, HL_COMMENT, row->rsize - i);
                break;
            }
        }

        if (E->syntax == NULL ||
            !(E->syntax->flags & HL_HIGHLIGHT_STRINGS))
            goto AFTER_HIGHLIGHT_STRINGS;

        ////////// Highlight Strings //////////
        if (in_string) {
            row->highlight[i] = HL_STRING;
            if (c == '\\' && i + 1 < row->rsize) {
                row->highlight[i+1] = HL_STRING;
                i += 2;
                continue;
            }

            if (in_string == c)
                in_string = 0;
            i++;
            continue;
        }
		
        if (c == '\'' || c == '"') {
            row->highlight[i] = HL_STRING;
            in_string = c;
            i++;
            continue;
        }

    AFTER_HIGHLIGHT_STRINGS:

        prev_sep = (i <= 0 ? true : is_separator(row->render[i-1]));
		
        if (E->syntax == NULL ||
            !(E->syntax->flags & HL_HIGHLIGHT_NUMBERS))
            goto AFTER_HIGHLIGHT_NUMBERS;


        ////////// Highlight Hexadecimal Numbers //////////
        bool prev_hl_hex_num =
            (i < 0 ? false : row->highlight[i-1] == HL_HEX_NUMBER);

        if (prev_sep && !prev_hl_hex_num && c == '0' &&
            i + 1 < row->rsize &&
            tolower(row->render[i+1]) == 'x') {
            memset(row->highlight + i, HL_HEX_NUMBER, 2);
            i += 2;
            continue;
        }

        if (prev_hl_hex_num &&
            (isdigit((unsigned char) c) ||
             (tolower(c) >= 'a' && tolower(c) <= 'f'))) {
            row->highlight[i] = HL_HEX_NUMBER;
            i++;
            continue;
        }

        ////////// Highlight Decimal Numbers //////////
        bool prev_hl_dec_num =
            (i < 0 ? false : row->highlight[i-1] == HL_DEC_NUMBER);

        // Begin highlighting a sequence of decimal digits with possibly
        // a single decimal point
        if (prev_sep && !prev_hl_dec_num &&
            isdigit((unsigned char) c)) {
            row->highlight[i] = HL_DEC_NUMBER;
            i++;
            found_dec_point = false;
            continue;
        }

        // Highlighting digits in a middle of a decimal sequence
        if (prev_hl_dec_num && isdigit((unsigned char) c)) {
            row->highlight[i] = HL_DEC_NUMBER;
            i++;
            continue;
        }

        // Highlighting the decimal point in a middle of a decimal sequence
        if (prev_hl_dec_num && c == '.' && !found_dec_point) {
            row->highlight[i] = HL_DEC_NUMBER;
            i++;
            found_dec_point = true;
            continue;
        }

    AFTER_HIGHLIGHT_NUMBERS:

        if (!prev_sep || keywords == NULL)
            goto AFTER_HIGHLIGHT_KEYWORDS;

        ////////// Highlight Keywords //////////
        int j;
        for (j = 0; keywords[j]; j++) {
            int klen = strlen(keywords[j]);
            bool kw2 = keywords[j][klen-1] == '|';
            if (kw2)
                klen--;

            if (!strncmp(row->render+i, keywords[j], klen) &&
                is_separator(row->render[i + klen])) {
                memset(row->highlight + i, (kw2 ? HL_KEYWORD2 : HL_KEYWORD1), klen);
                i += klen;
                break;
            }
        }
        if (keywords[j])
            continue;

    AFTER_HIGHLIGHT_KEYWORDS:
			
        i++;
    }

    row->hl_open_comment = in_comment;

    editor_highlight_matched_word(E, row);
}

int editor_syntax_to_color(int hl)
{
    switch(hl) {
    case HL_HEX_NUMBER:
    case HL_DEC_NUMBER: return 31;
    case HL_MATCH:      return 34;
    case HL_STRING:     return 35;
    case HL_MLCOMMENT:
    case HL_COMMENT:    return 32;
    case HL_KEYWORD1:   return 36;
    case HL_KEYWORD2:   return 33;
    default:            return 37;
    }
}

void editor_select_syntax_highlight(editor_config *E)
{
    if (E->filename == NULL)
        return;
    E->syntax = NULL;
    char *ext = strrchr(E->filename, '.');
	
    for (int i = 0; i < HLDB_ENTRIES; i++) {
        editor_syntax *s = &HLDB[i];
        char *pattern;
        int j = 0;
        while ((pattern = s->file_match[j]) && pattern) {
            bool is_ext = (pattern[0] == '.');
            if ((is_ext && ext && !strcmp(ext, pattern)) ||
                (!is_ext && strstr(E->filename, pattern))) {
                E->syntax = s;
                return;
            }
            j++;
        }
    }
}


//////////////////// Row Operations ////////////////////

int editor_row_cx_to_rx(erow *row, int cx)
{
    int rx = 0;
    int j;
    for (j = 0; j < cx; j++) {
        if (row->chars[j] == '\t')
            rx += (KILO_TAB_STOP - 1) - (rx % KILO_TAB_STOP);
        rx++;
    }
    return rx;
}

int editor_row_rx_to_cx(erow *row, int rx)
{
    int cur_rx = 0;
    int cx;
    for (cx = 0; cx < row->size; cx++) {
        if (row->chars[cx] == '\t')
            cur_rx += (KILO_TAB_STOP - 1) - (cur_rx % KILO_TAB_STOP);
        cur_rx++;

        if (cur_rx > rx)
            return cx;
    }

    return cx;
}

void editor_update_row(erow *row)
{
    int tabs = 0;
    int j;
    for (j = 0; j < row->size; j++)
        if (row->chars[j] == '\t')
            tabs++;
	
    free(row->render);
    row->render = malloc(row->size + tabs*(KILO_TAB_STOP - 1) + 1);

    if (row->render == NULL)
        die("Failed to allocate space for rendering characters");

    int idx = 0;
    for (j = 0; j < row->size; j++) {
        if (row->chars[j] == '\t') {
            row->render[idx++] = ' ';
            while (idx % KILO_TAB_STOP != 0)
                row->render[idx++] = ' ';
        } else {
            row->render[idx++] = row->chars[j];
        }
    }
    row->render[idx] = '\0';
    row->rsize = idx;
}

void editor_insert_row(editor_config *E, int at, char *line, size_t len)
{
    if (at < 0 || at > E->numrows)
        return;
	
    E->rows = realloc(E->rows, sizeof(erow) * (E->numrows + 1));
    if (E->rows == NULL)
        die("Failed to allocate memory for a new row");
	
    memmove(E->rows + at + 1, E->rows + at, sizeof(erow) * (E->numrows - at));
    for (int j = at + 1; j <= E->numrows; j++)
        E->rows[j].idx++;

    E->rows[at].idx = at;
    E->rows[at].size = len;
    E->rows[at].chars = malloc(len + 1);
    memcpy(E->rows[at].chars, line, len);
    E->rows[at].chars[len] = '\0';

    E->rows[at].rsize = 0;
    E->rows[at].render = NULL;
    E->rows[at].highlight = NULL;
    E->rows[at].hl_open_comment = 0;
    editor_update_row(E->rows + at);
	
    E->numrows++;
}

void editor_append_row(editor_config *E, char *line, size_t len)
{
    editor_insert_row(E, E->numrows, line, len);
}

void editor_free_row(erow *row)
{
    free(row->render);
    free(row->chars);
    free(row->highlight);
}

void editor_del_row(editor_config *E, int at)
{
    if (at < 0 || at >= E->numrows)
        return;

    editor_free_row(&E->rows[at]);
    memmove(&E->rows[at], &E->rows[at+1], sizeof(erow) * (E->numrows - at - 1));
    for (int j = at; j < E->numrows - 1; j++)
        E->rows[j].idx--;
    E->numrows--;
    E->dirty++;
}

void editor_row_insert_char(erow *row, int at, int c)
{
    if (at < 0 || at > row->size)
        at = row->size;
    row->chars = realloc(row->chars, row->size + 2);
    memmove(row->chars + at + 1, row->chars + at, row->size + 1 - at);
    row->size++;
    row->chars[at] = c;
    editor_update_row(row);
}

int editor_row_del_char(erow *row, int at)
{
    if (at < 0 || at >= row->size)
        return -1;
	
    memmove(row->chars + at, row->chars + at + 1, row->size - at);
    row->size--;
    editor_update_row(row);
    return 0;
}

void editor_row_append_string(editor_config *E, erow *row, char *s, size_t len)
{
    row->chars = realloc(row->chars, row->size + len + 1);
    memcpy(row->chars + row->size, s, len);
    row->size += len;
    row->chars[row->size] = '\0';
    editor_update_row(row);
    E->dirty++;
}


//////////////////// Editor Operations ////////////////////

void editor_insert_char(editor_config *E, int c)
{
    if (E->cy == E->numrows)
        editor_append_row(E, "", 0);
    editor_row_insert_char(&E->rows[E->cy], E->cx, c);
    E->cx++;
    E->dirty++;
}

void editor_del_char(editor_config *E)
{
    if (E->cy > E->numrows)
        return;
    if (E->cx == 0 && E->cy == 0)
        return;

    erow *row = E->rows + E->cy;
    if (E->cy == E->numrows) {
        E->cx = E->rows[E->cy - 1].size;
        E->cy --;
    } else if (E->cx > 0) {
        editor_row_del_char(row, E->cx - 1);
        E->cx--;
    } else {
        erow *prev_row = &E->rows[E->cy - 1];
        int psize = prev_row->size;
        editor_row_append_string(E, prev_row, row->chars, row->size);
        editor_del_row(E, E->cy);
        E->cx = psize;
        E->cy--;
    }
	
    E->dirty++;
}

void editor_insert_new_line(editor_config *E)
{
    if (E->cy < 0 || E->cy > E->numrows)
        return;

    if (E->cy == E->numrows) {
        editor_append_row(E, "", 0);
    } else {
        erow *row = &E->rows[E->cy];
        assert(row != NULL);
        editor_insert_row(E, E->cy + 1, &row->chars[E->cx], row->size - E->cx);
        // The following assignment is necessary because editor_insert_row
        // reallocates the memory of rows
        row = &E->rows[E->cy]; 
        row->size = E->cx;
        row->chars[E->cx] = '\0';
    }

    // Insert the same amount of prefixing tabs as the current line
    int num_tabs = 0;
    erow *row = &E->rows[E->cy];
    while (row->chars[num_tabs] == '\t')
        num_tabs++;
	
    editor_move_cursor(E, ARROW_RIGHT);
    for (int j = 0; j < num_tabs; j++)
        editor_insert_char(E, '\t');
    editor_update_row(row);
}


//////////////////// File I/O ////////////////////

char *editor_rows_to_string(editor_config *E, size_t *buflen)
{
    size_t total_len = 0;
    int j;
    for (j = 0; j < E->numrows; j++)
        total_len += E->rows[j].size + 1;
    *buflen = total_len;

    char *buf = malloc(total_len);
    char *p = buf;
    for (j = 0; j < E->numrows; j++) {
        memcpy(p, E->rows[j].chars, E->rows[j].size);
        p += E->rows[j].size;
        *p++ = '\n';
    }

    return buf;
}

void editor_save(editor_config *E)
{
    if (E->filename == NULL) {
        E->filename = editor_prompt(E, "Save as: %s", NULL);
        if (E->filename == NULL) {
            editor_set_status_msg(E, "Save aborted.");
            return;
        }
        editor_select_syntax_highlight(E);
    }


    size_t len;
    char *buf = editor_rows_to_string(E, &len);

    FILE *fd = fopen(E->filename, "wb");
    if (fd != NULL) {
        if (fwrite(buf, 1, len, fd) == len) {
            fclose(fd);
            free(buf);
            E->dirty = 0;
            editor_set_status_msg(E, "%d bytes written to disk", len);
            return;
        }
        fclose(fd);
    }	
    free(buf);
    editor_set_status_msg(E, "Save failed! I/O Error: %s", strerror(errno));
}

void editor_open(editor_config *E, const char *filename)
{
    free(E->filename);
    E->filename = strdup(filename);

    FILE *fp = fopen(filename, "r");
    char buf[80];
    if (!fp) {
        snprintf(buf, sizeof(buf), "Failed to open '%s'", filename);
        die(buf);
    }
	
    char *line = NULL;
    size_t linecap = 0;
    ssize_t linelen;

    while ((linelen = getline(&line, &linecap, fp)) != -1) {
        while (linelen > 0 &&
               (line[linelen - 1] == '\n' ||
                line[linelen - 1] == '\r'))
            linelen--;
        editor_append_row(E, line, linelen);
    }

    free(line);
    fclose(fp);

    E->dirty = 0;	
    editor_select_syntax_highlight(E);
}


//////////////////// Find ////////////////////

void editor_find_next_str(editor_config *E, char *str, int rx, int cy)
{
    if (E->numrows == 0)
        return;
	
    int row_counts = 0;
    int len = strlen(str);

    if (E->last_match_cy >= 0)
        rx += len;
	
    do {
        erow *row = &E->rows[cy];		
        char *match = strstr(row->render + rx, str);
        if (match) {
            E->last_match_rx = match - row->render;
            E->last_match_cy = cy;
            E->last_match_len = len;
            return;
        }

        cy++;
        row_counts++;
        if (cy >= E->numrows)
            cy = 0;
        rx = 0;
    } while (row_counts <= E->numrows);
}

char *find_str_rev(char *str, int slen, char *query, int qlen)
{
    if (slen < qlen)
        return NULL;

    char *pos = str + slen - qlen;
    while (pos >= str) {
        bool found = true;
        for (int i = 0; i < qlen; i++) {
            if (pos[i] != query[i]) {
                found = false;
                break;
            }
        }
        if (found)
            return pos;
        pos--;
    }

    return NULL;
}

void editor_find_prev_str(editor_config *E, char *str, int rx, int cy)
{
    if (E->numrows == 0)
        return;

    int row_counts = 0;
    int len = strlen(str);
	
    do {
        erow *row = &E->rows[cy];		
        char *match = find_str_rev(row->render, rx, str, len);
        if (match) {
            E->last_match_rx = match - row->render;
            E->last_match_cy = cy;
            E->last_match_len = len;
            return;
        }

        cy--;
        row_counts++;
        if (cy < 0)
            cy = E->numrows - 1;
        rx = E->rows[cy].rsize;
    } while (row_counts <= E->numrows);
}

void editor_find_callback(editor_config *E, char *query, int key)
{
    if (key == '\r' || key == ESC) {
        E->last_match_rx = -1;
        E->last_match_cy = -1;
        E->last_match_len = 0;
        E->find_direction = 1;
        return;
    } else if (key == ARROW_RIGHT || key == ARROW_DOWN) {
        E->find_direction = 1;
    } else if (key == ARROW_LEFT || key == ARROW_UP) {
        E->find_direction = -1;
    } else {
        E->last_match_rx = -1;
        E->last_match_cy = -1;
        E->last_match_len = 0;
        E->find_direction = 1;
    }

    E->rx_scroll_addendum = 1;

    int start_rx = 0, start_cy = 0;
    if (E->last_match_cy >= 0) {
        start_rx = E->last_match_rx;
        start_cy = E->last_match_cy;
    }

    if (E->find_direction > 0)
        editor_find_next_str(E, query, start_rx, start_cy);
    else
        editor_find_prev_str(E, query, start_rx, start_cy);

    if (E->last_match_cy >= 0) {
        E->cy = E->last_match_cy;
        E->cx = editor_row_rx_to_cx(&E->rows[E->last_match_cy], E->last_match_rx);
        E->rowoff = E->numrows;
        E->rx_scroll_addendum = strlen(query);
    }
}

void editor_find(editor_config *E)
{
    int saved_cx = E->cx;
    int saved_cy = E->cy;
    int saved_coloff = E->coloff;
    int saved_rowoff = E->rowoff;
	
    char *query =
        editor_prompt(E,
                      "Search: %s (ESC/Enter to Cancel, Arrows to Search Next)",
                      editor_find_callback);
    E->rx_scroll_addendum = 1;

    if (query) {
        free(query);
    } else {
        E->cx = saved_cx;
        E->cy = saved_cy;
        E->coloff = saved_coloff;
        E->rowoff = saved_rowoff;
    }
}


//////////////////// Output ////////////////////

void editor_scroll(editor_config *E)
{
    E->rx = 0;
    if (E->cy < E->numrows)
        E->rx = editor_row_cx_to_rx(E->rows + E->cy, E->cx);
	
    if (E->cy < E->rowoff)
        E->rowoff = E->cy;

    if (E->cy >= E->rowoff + E->screenrows)
        E->rowoff = E->cy + 1 - E->screenrows;

    if (E->rx < E->coloff)
        E->coloff = E->rx;

    if (E->rx + E->rx_scroll_addendum > E->coloff + E->screencols)
        E->coloff = E->rx + E->rx_scroll_addendum - E->screencols;
}

void editor_draw_blank_line(editor_config *E, abuf *ab, int y)
{
    if (E->numrows == 0 && y == E->screenrows/2) {
        char welcome[80];
        int welcomelen =
            snprintf(welcome, sizeof(welcome),
                     "Kilo editor -- version %s",
                     KILO_VERSION);
        if (welcomelen > E->screencols)
            welcomelen = E->screencols;

        int padding = (E->screencols - welcomelen)/2;
        if (padding) {
            abuf_append(ab, "~", 1);
            padding--;
        }
        while (padding--)
            abuf_append(ab, " ", 1);

        abuf_append(ab, welcome, welcomelen);
    } else {
        abuf_append(ab, "~", 1);
    }
}

//
//       off1        
//        |<-----len1------>|
//                    |<-------len2------->|
//                   off2
//
void find_intersection(int off1, int len1, int off2, int len2,
                       int *inter_pos, int *inter_len)
{
    if (off1 + len1 <= off2 || off2 + len2 <= off1) {
        *inter_pos = -1;
        *inter_len = 0;
        return;
    }

    *inter_pos = MAX(off1, off2);
    *inter_len = MIN(off1+len1, off2+len2) - *inter_pos;
}

void editor_draw_row(editor_config *E, erow *row, abuf *ab)
{
    int len = row->rsize - E->coloff;
    if (len < 0)
        len = 0;
    if (len > E->screencols)
        len = E->screencols;

    editor_update_syntax(E, row);
    char *c = row->render + E->coloff;
    unsigned char *hl = row->highlight + E->coloff;
    int current_color = -1;
    for (int j = 0; j < len; j++) {
        if (iscntrl((unsigned char)c[j])) {
            char sym = (c[j] <= 26 ? '@' + c[j] : '?');
            abuf_append(ab, CSI "7m", 4);
            abuf_append(ab, &sym, 1);
            abuf_append(ab, CSI "m", 4);
            if (current_color != -1) {
                char buf[16];
                int clen = snprintf(buf, sizeof(buf), CSI "%dm", current_color);
                abuf_append(ab, buf, clen);
            }
        } else if (hl[j] == HL_NORMAL) {
            if (current_color != -1) {
                abuf_append(ab, CSI "39m", 5);
                current_color = -1;
            }
            abuf_append(ab, c+j, 1);
        } else {
            int color = editor_syntax_to_color(hl[j]);
            if (color != current_color) {
                char buf[16];
                int clen = snprintf(buf, sizeof(buf), CSI "%dm", color);
                abuf_append(ab, buf, clen);
                current_color = color;
            }
            abuf_append(ab, c+j, 1);
        } 
    }
    abuf_append(ab, CSI "39m", 5);
}

void editor_draw_rows(editor_config *E, abuf *ab)
{
    for (int y = 0; y < E->screenrows; y++) {
        int filerow = y + E->rowoff;
        if (filerow >= E->numrows) {
            editor_draw_blank_line(E, ab, y);
        } else {
            editor_draw_row(E, &E->rows[filerow], ab);
        }
	
        abuf_append(ab, CSI "K", 3);
        abuf_append(ab, "\r\n", 2);
    }
}

void editor_draw_status_bar(editor_config *E, abuf *ab)
{
    abuf_append(ab, CSI "7m", 4);
    char status[80], rstatus[80];
    int len = snprintf(
        status, sizeof(status), "%.20s - %d lines %s",
        E->filename ? E->filename : "[No Name]",
        E->numrows,
        E->dirty ? "(modified)" : "");	
    int rlen = snprintf(rstatus, sizeof(rstatus), "%s | %d, %d",
                        E->syntax ? E->syntax->file_type : "no ft",
                        E->cy + 1, E->rx + 1);
    if (len > E->screencols)
        len = E->screencols;
    abuf_append(ab, status, len);
			   
    while (len < E->screencols - rlen) {
        abuf_append(ab, " ", 1);
        len++;
    }
    abuf_append(ab, rstatus, rlen);
		
    abuf_append(ab, CSI "m", 3);
    abuf_append(ab, "\r\n", 3);
}

void editor_draw_message_bar(editor_config *E, abuf *ab)
{
    abuf_append(ab, CSI "K", 3);
    int msglen = strlen(E->statusmsg);
    if (msglen > E->screencols)
        msglen = E->screencols;
    if (msglen && time(NULL) - E->statusmsg_time < 5)
        abuf_append(ab, E->statusmsg, msglen);
}

void editor_refresh_screen(editor_config *E)
{
    editor_scroll(E);
	
    abuf ab = ABUF_INIT;

    abuf_append(&ab, CSI "?25l", 6);
    abuf_append(&ab, CSI "H", 3);
	
    editor_draw_rows(E, &ab);

    editor_draw_status_bar(E, &ab);
    editor_draw_message_bar(E, &ab);


    char buf[32];
    snprintf(buf, sizeof(buf), CSI "%d;%dH",
             E->cy - E->rowoff +1,
             E->rx - E->coloff +1);
    abuf_append(&ab, buf, strlen(buf));
		
    abuf_append(&ab, CSI "?25h", 6);

    write_stdout(ab.b, ab.len);
    abuf_free(&ab);
}

void editor_set_status_msg(editor_config *E, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(E->statusmsg, sizeof(E->statusmsg), fmt, ap);
    va_end(ap);
    E->statusmsg_time = time(NULL);
}


//////////////////// Input ////////////////////

void editor_move_cursor(editor_config *E, int key)
{
    erow *row = (E->cy >= E->numrows ? NULL : E->rows + E->cy);

    switch(key) {
    case ARROW_LEFT:
        if (E->cx > 0) {
            E->cx--;
        } else if (E->cy > 0) {
            E->cy--;
            E->cx = E->rows[E->cy].size;
        }
        break;
    case ARROW_RIGHT:
        if (row && E->cx < row->size) {
            E->cx++;
        } else if (E->cy < E->numrows) {
            E->cy++;
            E->cx = 0;
        }
        break;
    case ARROW_UP:
        if (E->cy > 0)
            E->cy--;
        break;
    case ARROW_DOWN:
        if (E->cy < E->numrows)
            E->cy++;
        break;
    }

    row = (E->cy >= E->numrows ? NULL : E->rows + E->cy);
    int rowlen = row ? row->size : 0;
    if (E->cx > rowlen)
        E->cx = rowlen;
}

void editor_process_keypress(editor_config *E)
{
    static int quit_times = KILO_QUIT_TIMES;
		
    int c = editor_read_key();

    switch (c) {
    case '\r':
        editor_insert_new_line(E);
        break;
    case CTRL_KEY('q'):
        if (E->dirty && quit_times > 0) {
            editor_set_status_msg(
                E,
                "WARNING!! File has unsaved changes. Press Ctrl-Q again to quit.");
            quit_times--;
            return;
        }
        write_stdout(CSI "2J", 4);
        write_stdout(CSI "H", 3);
        exit(0);
        break;
    case CTRL_KEY('s'):
        editor_save(E);
        break;
    case ARROW_UP:
    case ARROW_DOWN:
    case ARROW_LEFT:
    case ARROW_RIGHT:
        editor_move_cursor(E, c);
        break;
    case PAGE_DOWN:
    case PAGE_UP:
    {
        if (c == PAGE_UP) {
            E->cy = E->rowoff;
        } else if (c == PAGE_DOWN) {
            E->cy = E->rowoff + E->screenrows - 1;
            if (E->cy > E->numrows)
                E->cy = E->numrows;
        }

        int times = E->screenrows;
        while (times--)
            editor_move_cursor(E, c == PAGE_UP ? ARROW_UP : ARROW_DOWN);
    }
    break;
    case HOME_KEY:
        E->cx = 0;
        break;
    case END_KEY:
        if (E->cy < E->numrows)
            E->cx = E->rows[E->cy].size;
        else
            E->cx = 0;
        break;
    case CTRL_KEY('f'):
        editor_find(E);
        break;
    case BACKSPACE:
    case CTRL_KEY('h'):
    case DEL_KEY:
        if (c == DEL_KEY)
            editor_move_cursor(E, ARROW_RIGHT);
        editor_del_char(E);
        break;
    case CTRL_KEY('l'):
    case ESC:
        break;
		
    default:
        editor_insert_char(E, c);
    }

    quit_times = KILO_QUIT_TIMES;
}

char *editor_prompt(editor_config *E, char *prompt,
                    void (*callback)(editor_config *E, char *query, int key))
{
    int buflen = 128;
    char *buf = malloc(buflen);
    buf[0] = '\0';
    int pos = 0;

    while (1) {
        editor_set_status_msg(E, prompt, buf);
        editor_refresh_screen(E);

        int c = editor_read_key();
        if (c == BACKSPACE) {
            if (pos > 0)
                buf[--pos] = '\0';
        } else if (c == ESC) {
            editor_set_status_msg(E, "");
            if (callback)
                callback(E, buf, c);
            free(buf);
            return NULL;
        } else if (c == '\r') {
            if (pos != 0) {
                editor_set_status_msg(E, "");
                if (callback)
                    callback(E, buf, c);
                return buf;
            }
        } else if (!iscntrl(c) && c < 128) {
            if (pos >= buflen - 1) {
                buflen *= 2;
                buf = realloc(buf, buflen);
            }
            buf[pos++] = c;
            buf[pos] = '\0';
        }

        if (callback)
            callback(E, buf, c);
    }
}


//////////////////// Init ////////////////////

void editor_init(editor_config *E)
{
    E->cx = E->cy = 0;
    E->rx = 0;
    E->numrows = 0;
    E->rows = NULL;
    E->rowoff = 0;
    E->coloff = 0;
    E->dirty = 0;
    E->last_match_rx = -1;
    E->last_match_cy = -1;
    E->last_match_len = 0;
    E->find_direction = 1;
    E->rx_scroll_addendum = 1;
    E->filename = NULL;
    E->statusmsg[0] = '\0';
    E->statusmsg_time = 0;
    E->syntax = NULL;
	
    if (get_window_size(&E->screenrows, &E->screencols) == -1)
        die("get_window_size failed in editor_init");

    E->screenrows -= 2;
}
