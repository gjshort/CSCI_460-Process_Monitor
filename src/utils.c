#include <poll.h>
#include <ctype.h>
#include <stdio.h>
#include "utils.h"


/**
 * @brief Return the relevant stdin poll event, if any.
 *
 * @param poll_stdin Poll descriptor containing the returned event flags.
 * @return POLLIN when input is ready, or -1 for an error or unsupported event.
 */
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


/**
 * @brief Check whether a string contains only decimal digits.
 *
 * @param s String to examine.
 * @return 1 if the nonempty string contains only digits, or 0 otherwise.
 */
int digits_only(const char *s)
{
    if (*s == '\0') return 0;
    for (; *s != '\0'; ++s)
        if (!isdigit((unsigned char)*s)) return 0;
    return 1;
}


/**
 * @brief Compare two long integers for sorting.
 *
 * @param n1 Pointer to the first long integer.
 * @param n2 Pointer to the second long integer.
 * @return A negative value if the first is smaller, zero if equal, or a
 *         positive value if the first is larger.
 */
int comp_ints(const void *n1, const void *n2)
{
    long x = *((long*)n1);
    long y = *((long*)n2);

    if (x > y) return 1;
    if (x < y) return -1;
    return 0;
}


/**
 * @brief Print command usage and interaction guidance.
 */
void print_help()
{
    printf("                       HELP PAGE\n");
    printf("Press 'Enter' in live mode to pause and open command mode.\n");
    printf("The list resumes automatically after entering 'list'.\n\n");
    printf("help          Show this help page.\n");
    printf("list          Return to the automatically refreshing process list.\n");
    printf("status <PID>  Show process status information.\n");
    printf("stat <PID>    Show key process statistics.\n");
    printf("cmdline <PID> Show the process command-line arguments.\n");
    printf("maps <PID>    Show the process memory mappings.\n");
    printf("              permissions: r=read, w=write, x=execute,\n");
    printf("              p=private (copy-on-write), s=shared mapping.\n");
    printf("fd <PID>      Show open file descriptors and their targets.\n");
    printf("tasks <PID>   Show the process threads and their states.\n");
    printf("cpuinfo       Show CPU information.\n");
    printf("meminfo       Show memory information.\n");
    printf("              MemAvailable is memory available for new work without swapping;\n");
    printf("              MemFree is unused RAM.\n");
    printf("uptime        Show system uptime and CPU idle time.\n");
    printf("quit          Exit procmon.\n");
}


/**
 * @brief Print the procmon ASCII-art header.
 */
void print_header()
{
    FILE *art = fopen("procmon_ascii.txt", "r");
    if (art == NULL)
    {
        printf("Could not open ascii art\n");
        return;
    }

    char buffer[512];
    int chars_read = 0;

    while((chars_read = fread(buffer, sizeof(char), sizeof(buffer), art)) != 0)
    {
        fwrite(buffer, sizeof(char), chars_read, stdout);
    }


    printf("\n");
    fclose(art);
}


/**
 * @brief Print a duration in days, hours, minutes, and seconds.
 *
 * @param seconds Duration in whole seconds.
 */
void print_formatted_seconds(long seconds)
{
    long days = seconds / 86400;
    seconds %= 86400;

    long hours = seconds / 3600;
    seconds %= 3600;

    long minutes = seconds / 60;
    long disp_sec = seconds % 60;

    printf("%ld days, %ld hours, %ld minutes, %ld seconds\n",
           days, hours, minutes, disp_sec);
}