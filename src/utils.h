#ifndef UTILS_H
#define UTILS_H

#include <poll.h>

int check_revents(struct pollfd *poll_stdin);
int digits_only(const char *s);
int comp_ints(const void *n1, const void *n2);
void print_header();
void print_help();
void print_formatted_seconds(long seconds);

#endif