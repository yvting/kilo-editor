/* #include <stdlib.h> */
/* #include <stdio.h> */
/* #include <errno.h> */
#include "terminal.h"
#include "editor.h"

int main(int argc, char *argv[])
{
    editor_config E;
    enable_raw_mode();
    editor_init(&E);
    if (argc >= 2) {
        editor_open(&E, argv[1]);
    }

    editor_set_status_msg(&E, "HELP: Ctrl-S = Save | Ctrl-F = Find | Ctrl-Q = Quit");
    while (1) {
        editor_refresh_screen(&E);
        editor_process_keypress(&E);
		
        /*
          int nread;
          char c;

          while ((nread = read_stdin(&c, 1)) != 1) {
          if (nread == -1 && errno != EAGAIN)
          die ("read failed in editor_read_key");
          }

          if (c == CTRL_KEY('q'))
          break;
		
          if (iscntrl(c)) {
          printf("%d\r\n", c);
          } else {
          printf("%d ('%c')\r\n", c, c);
          }
        */
    }

    return 0;
}
