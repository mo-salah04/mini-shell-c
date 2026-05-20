CC = gcc
CFLAGS = -Wall -Wextra -std=c11
TARGET = mini_shell

all: $(TARGET)

$(TARGET): mini_shell.c
	$(CC) $(CFLAGS) mini_shell.c -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) *.o
