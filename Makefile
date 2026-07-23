CC = cc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -g
LDFLAGS =
OUTPUT = kilo
TARGETS = kilo.o terminal.o append_buf.o editor.o

.PHONY: always_compile clean

$(OUTPUT): $(TARGETS)
	$(CC) $^ -o $@ $(LDLAGS)
	@echo "Done."

$(TARGETS): %.o : always_compile
	$(CC) -c $*.c $(CFLAGS)

clean:
	rm $(OUTPUT) *.o

