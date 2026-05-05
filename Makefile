CC = gcc
CFLAGS = $(shell pkg-config --cflags gtk+-3.0)
LIBS = $(shell pkg-config --libs gtk+-3.0)
TARGET = SchedulerSimulator

all: $(TARGET)

$(TARGET): main.o gui.o
	$(CC) -o $(TARGET) main.o gui.o $(LIBS)

main.o: main.c main.h gui.h
	$(CC) -c main.c $(CFLAGS)

gui.o: gui.c gui.h main.h
	$(CC) -c gui.c $(CFLAGS)

clean:
	del *.o $(TARGET).exe
