#include <stdlib.h>
#include <string.h>
#include "append_buf.h"

void abuf_append(abuf *ab, const char *s, int len)
{
    char *new = realloc(ab->b, ab->len + len);
    if (new == NULL)
        return;

    memcpy(new + ab->len, s, len);
    ab->b = new;
    ab->len += len;
}

void abuf_free(abuf *ab)
{
    free(ab->b);
}
