SRCS	= main.c store.c
HDRS	= store.h
CC		= gcc
CFLAGS	= -Wall -Wextra -std=c99

inventory: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o inventory

.PHONY: clean
	rm -f inventory checker