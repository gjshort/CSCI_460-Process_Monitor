#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "cmd.h"
#include "proc.h"
#include "utils.h"

static const char *help = "help";
static const char *list = "list";
static const char *status = "status";
static const char *stat = "stat";
static const char *cmdline = "cmdline";
static const char *maps = "maps";
static const char *fd = "fd";
static const char *tasks = "tasks";
static const char *cpu = "cpuinfo";
static const char *mem = "meminfo";
static const char *uptime = "uptime";
static const char *quit = "quit";

#define INPUT_BUF_SIZE 24

int cmd_mode()
{
    int retval = 0;
    int in_menu = 1;
    char input_buf[INPUT_BUF_SIZE];
    char cmd[INPUT_BUF_SIZE];
    int arg = -1;

    ssize_t read_ret = 0;

    read_ret = read(STDIN_FILENO, input_buf, INPUT_BUF_SIZE); // Flush out the \n from menu entry

    while (in_menu)
    {
        printf("procmon> ");
        fflush(stdout);

        // Read terminal input
        read_ret = read(STDIN_FILENO, input_buf, INPUT_BUF_SIZE - 1);
        if (read_ret == -1)
        {
            printf("Error reading STDIN\n");
            return -1;
        }
        else if (read_ret == 0) // EOF
        {
            return -1; 
        }
        else if (read_ret < INPUT_BUF_SIZE)
        {

            input_buf[read_ret] = '\0';

            // Strip possible trailing newline from read
            int buf_str_len = strnlen(input_buf, sizeof(input_buf));
            if (buf_str_len > 0 && input_buf[buf_str_len - 1] == '\n')
            {
                input_buf[buf_str_len - 1] = '\0';
            }

            // Parse input buffer
            int scan_match = sscanf(input_buf, "%s %d", cmd, &arg); // Arg's sign is checked later
            printf("==========================================================================\n");

            // Only a string has been entered (or second item was not an int)
            if (scan_match == 1)
            {
                if (strncmp(cmd, help, INPUT_BUF_SIZE) == 0)
                {
                    // help_func
                    print_help();
                }
                else if (strncmp(cmd, list, INPUT_BUF_SIZE) == 0) // Exit CMD Mode
                {
                    in_menu = 0;
                }
                else if (strncmp(cmd, cpu, INPUT_BUF_SIZE) == 0)
                {
                    // Display cpuinfo
                    print_cpu_info();
                }
                else if (strncmp(cmd, mem, INPUT_BUF_SIZE) == 0)
                {
                    // Display meminfo
                    print_mem_info();
                }
                else if (strncmp(cmd, uptime, INPUT_BUF_SIZE) == 0)
                {
                    // Display uptime info
                    print_uptime_info();
                }
                else if (strncmp(cmd, quit, INPUT_BUF_SIZE) == 0)
                {
                    // Quit command
                    in_menu = 0;
                    retval = -1;
                }
                else 
                {
                    printf("Invalid Command\n");
                }
            }

            // A string and an int have been entered (i.e. a command and a PID)
            else if (scan_match == 2 && arg > 0)
            {
                if (strncmp(cmd, status, INPUT_BUF_SIZE) == 0)
                {
                    // Display /proc/PID/status
                    print_pid_status(getuid(), arg);
                }
                else if (strncmp(cmd, stat, INPUT_BUF_SIZE) == 0)
                {
                    // stat display (see Appendix below)
                    print_pid_stat(getuid(), arg);
                }
                else if (strncmp(cmd, cmdline, INPUT_BUF_SIZE) == 0)
                {
                    // Display cmdline info
                    print_pid_cmdline(arg);
                }
                else if (strncmp(cmd, maps, INPUT_BUF_SIZE) == 0)
                {
                    // Display maps info
                    print_pid_maps(arg);
                }
                else if (strncmp(cmd, fd, INPUT_BUF_SIZE) == 0)
                {
                    // Display fd info
                    print_pid_fd(getuid(), arg);
                }
                else if (strncmp(cmd, tasks, INPUT_BUF_SIZE) == 0)
                {
                    // Display tasks info
                    print_pid_tasks(getuid(), arg);
                }
                else
                {
                    printf("Invalid Command\n");
                }
            }

            // Invalid input
            else
            {
                printf("Invalid Command\n");
            }
        }

        printf("\n");
        // Clear buffers
        memset(input_buf, '\0', INPUT_BUF_SIZE);
        memset(cmd, '\0', INPUT_BUF_SIZE);

    }

    return retval;
}

//==================================================
// APPENDIX
//==================================================
/*
/proc/PID/stat fields:

#: Field        Meaning
1:  pid         Process ID
2:  comm        Parenthesized process name
3:  state       State code
4:  ppid        Parent PID
14: utime       Accumulated user-mode CPU ticks
15: stime       Accumulated kernel-mode CPU ticks
18: priority    Kernel-reported scheduling priority value
19: nice        Nice value
20: num_threads Thread count
22: starttime   Start time in ticks since boot
*/