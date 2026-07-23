CC = cc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -g

all: kilo
	@echo "Done."

kilo: kilo.o terminal.o append_buf.o editor.o
	$(CC) $^ -o $@ $(CFLAGS)

kilo.o: kilo.c terminal.h editor.h
	$(CC) -c $< $(CFLAGS)

terminal.o: terminal.c terminal.h
	$(CC) -c $< $(CFLAGS)

append_buf.o: append_buf.c append_buf.h
	$(CC) -c $< $(CFLAGS)

editor.o: editor.c editor.h append_buf.h terminal.h
	$(CC) -c $< $(CFLAGS)

.PHONY: clean

clean:
	rm kilo *.o
