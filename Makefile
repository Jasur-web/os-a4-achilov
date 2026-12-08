CC     = gcc
CFLAGS = -Wall -Wextra -O2 -pthread
TARGET = export_finder

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

run: $(TARGET)
	./$(TARGET) data/markets.csv 4 5

clean:
	rm -f $(TARGET) report.txt

.PHONY: all run clean
