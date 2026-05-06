# HaLa C core — build shared library
CC      ?= gcc
CFLAGS  := -std=c11 -O2 -fPIC -Wall -Wextra -Iinclude
LDFLAGS := -lm
SRCDIR  := src
INCDIR  := include
SRCS    := $(wildcard $(SRCDIR)/*.c)
OBJS    := $(SRCS:.c=.o)

# Output
ifeq ($(OS),Windows_NT)
  SHARED := libhala.dll
else
  UNAME := $(shell uname -s)
  ifeq ($(UNAME),Darwin)
    SHARED := libhala.dylib
  else
    SHARED := libhala.so
  endif
endif

.PHONY: all clean

all: $(SHARED)

$(SHARED): $(OBJS)
	$(CC) -shared -o $@ $^ $(LDFLAGS)

$(SRCDIR)/%.o: $(SRCDIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(SRCDIR)/*.o $(SHARED)
