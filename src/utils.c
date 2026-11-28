#include <poll.h>
#include <ctype.h>
#include <stdio.h>
#include "utils.h"


int check_revents(struct pollfd *poll_stdin)
{
    if (poll_stdin->revents & POLLIN) // Data to be read from terminal
    {
        return POLLIN;
    }
    else if (poll_stdin->revents & POLLHUP)
    {
        perror("Poll: stdin held up\n");
        return -1;
    }
    else if (poll_stdin->revents & POLLERR)
    {
        perror("Poll: error condition\n");
        return -1;
    }
    else if (poll_stdin->revents & POLLNVAL)
    {
        perror("Poll: stdin not open\n");
        return -1;
    }
    
    return -1;
}


// Provided Helper Function:
// Check if a string is only digits
int digits_only(const char *s)
{
    if (*s == '\0') return 0;
    for (; *s != '\0'; ++s)
        if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}


// Compares two integers. Returns:
// Negative int for *n1 < *n2
// Zero for *n1 = *n2
// Positive int for *n1 > *n2
// Used by qsort
int comp_ints(const void *n1, const void *n2)
{
    long x = *((long*)n1);
    long y = *((long*)n2);

    if (x > y) return 1;
    if (x < y) return -1;
    return 0;
}