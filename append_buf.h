#ifndef __APPEND_BUF_H__
#define __APPEND_BUF_H__

/*
 * Append buffers with dynmaically changing sizes
 */

//////////////////// Data ////////////////////

typedef struct {
    char *b;
    int len;
} abuf;

//////////////////// Define ////////////////////

#define ABUF_INIT (abuf){NULL, 0}


//////////////////// Append Buffer Operations ////////////////////

void abuf_append(abuf *ab, const char *s, int len);
void abuf_free(abuf *ab);

#endif
