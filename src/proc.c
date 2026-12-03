/**
 * @file proc.c
 * @brief Process information and /proc filesystem access functions.
 */

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include "proc.h"
#include "utils.h"

/**
 * @brief Print the column header for process status output.
 */
static void print_status_header()
{
    printf("PID     PPID    NAME                 STATE           RSS (KiB)    THREADS\n");
}


/**
 * @brief Check whether a PID's real UID matches the requested UID.
 *
 * @param user_id UID to compare with the process's real UID.
 * @param pid Process ID to inspect.
 * @return true if the UID matches, or false if it does not or cannot be read.
 */
static bool user_owns_pid(uid_t user_id, long pid)
{
    // Create file path to /proc/pid/status
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/status", pid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        return -1;
    }
    
    // Open proc's status file
    FILE *proc_file = fopen(path, "r");
    if (proc_file == NULL)
    {
        return -1;
    }

    // Parse /proc/PID/status fields
    char buffer[4096];
    char field[36];
    char value[36];

    // Check if this is a user's process
    while (fgets(buffer, sizeof(buffer), proc_file) != NULL)
    {
        int scan_ret = sscanf(buffer, "%35[^:]: %35[^, \n]", field, value);
        if (scan_ret == 2)
        {
            if (strncmp(field, "Uid", 4) == 0)
            {
                if (strtol(value, NULL, 10) != user_id)
                {
                    fclose(proc_file);
                    return false;
                }
                else
                {
                    fclose(proc_file);
                    return true;
                }
            }
        }
    }
    
    fclose(proc_file);
    return false;
}


/**
 * @brief Print selected fields from /proc/<PID>/stat.
 *
 * Field offsets and formats follow proc_pid_stat(5). The UID parameter is
 * reserved for the caller's UID-based process filtering.
 *
 * @param user_id UID used to filter process data.
 * @param pid Process ID to inspect.
 * @return Zero on success, or -1 if the file cannot be read or parsed.
 */
static int print_proc_stat(uid_t user_id, long pid)
{
    if (user_owns_pid(user_id, pid) == false)
    {
        printf("You don't own PID %ld\n", pid);
        return -1;
    }

    // Create file path to /proc/pid/status
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/stat", pid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        perror("Invalid /proc/<pid>/stat path");
        return -1;
    }
    
    // Open proc's stat file
    FILE *proc_file = fopen(path, "r");
    if (proc_file == NULL)
    {
        perror("Could not open /proc/PID/stat for some process");
        return -1;
    }

    // Parse /proc/PID/status fields
    char buffer[1024];
    
    // Copy the 1-line entry of stat into the buffer
    fgets(buffer, sizeof(buffer), proc_file);

    // Record Parsing variables
    char *token;
    int num_fields = 10;

    long field_pid;
    char name[16];
    char state;
    int ppid;
    unsigned long utime;
    unsigned long stime;
    long priority;
    long nice;
    long num_threads;
    unsigned long long starttime;

    // Find index bounds of process name
    int open_paren_idx = -1;
    int close_paren_idx = -1;
    int name_len = 0;
    for (unsigned i = 0; i < sizeof(buffer); i++)
    {
        // First instance of '('
        if (buffer[i] == '(' && open_paren_idx == -1) open_paren_idx = i;
        
        // Last instance of ')'
        if (buffer[i] == ')') close_paren_idx = i;
    }
    
    // String length error checking
    name_len = close_paren_idx - open_paren_idx - 1;
    // Indices not found
    if (open_paren_idx == -1 || close_paren_idx == -1)
    {
        goto error;
    }
    // String too large
    else if (name_len > 15)
    {
        goto error;
    }

    // Copy process name and print
    strncpy(name, buffer + open_paren_idx + 1, name_len);
    name[name_len] = '\0';
    printf("Process Name: %s\n", name);

    // Parse PID
    token = strtok(buffer, " ");
    if (token != NULL)
    {
        if (sscanf(token, "%ld ", &field_pid) == 1)
        {
            printf("PID: %ld\n", field_pid);
        }
        else { goto error; }
    }
    else { goto error; }
    
    // Parse and Print remaining relevant fields
    int scan_match = sscanf(buffer + close_paren_idx + 1, " %c %d %*s %*s %*s %*s %*s %*s %*s %*s %*s %lu %lu %*s %*s %ld %ld %ld %*s %llu %*s", 
                            &state, &ppid, &utime, &stime, &priority, &nice, &num_threads, &starttime);
    
    // Print All Values
    if (scan_match == num_fields - 2)
    {
        long ticks_per_sec = sysconf(_SC_CLK_TCK);
        double cpu_time = (utime + stime) / (double)ticks_per_sec;

        printf("State: %c\nPPID: %d\nCPU Time: %lf\n", state, ppid, cpu_time);
        printf("Priority: %ld\nNice: %ld\nNum Threads: %ld\nStart Time: %llu\n", priority, nice, num_threads, starttime);
    }
    else 
    {
        printf("%d", scan_match); 
        goto error; 
    }

    goto ret;

error:
    fclose(proc_file);
    printf("Error parsing /proc/%ld/stat\n", pid);
    return -1;

ret:
    fclose(proc_file);
    return 0;

} 


/**
 * @brief Print selected fields from /proc/<PID>/status.
 *
 * Processes whose UID does not match @p user_id are omitted.
 *
 * @param user_id UID whose process data may be displayed.
 * @param pid Process ID to inspect.
 * @return 0 on success, -1 if the process is unreadable, 1 if not owned
 *         by @p user_id.
 */
static int print_proc_status(uid_t user_id, long pid)
{
    // Create file path to /proc/pid/status
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/status", pid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        return -1;
    }
    
    // Open proc's status file
    FILE *proc_file = fopen(path, "r");
    if (proc_file == NULL)
    {
        return -1;
    }

    // Parse /proc/PID/status fields
    char buffer[4096];
    char field[36];
    char value[36];
    int owner_est = 0;

    char name[24];
    strncpy(name, "N/A", 4);
    char pid_str[24];
    strncpy(pid_str, "N/A", 4);
    char ppid[24];
    strncpy(ppid, "N/A", 4);
    char state[24];
    strncpy(state, "N/A", 4);
    char mem[24];
    strncpy(mem, "N/A", 4);
    char threads[24];
    strncpy(threads, "N/A", 4);

    while (fgets(buffer, sizeof(buffer), proc_file) != NULL)
    {
        int scan_ret = sscanf(buffer, "%35[^:]: %35[^, \n]", field, value);
        if (scan_ret == 2)
        {
            if (strncmp(field, "Name", 5) == 0)
            {
                strncpy(name, value, sizeof(name));
            }
            else if (strncmp(field, "Pid", 4) == 0)
            {
                strncpy(pid_str, value, sizeof(pid_str));
            }
            else if (strncmp(field, "PPid", 5) == 0)
            {
                strncpy(ppid, value, sizeof(ppid));
            }
            else if (strncmp(field, "State", 6) == 0)
            {
                strncpy(state, value, sizeof(state));
            }
            else if (strncmp(field, "VmRSS", 6) == 0)
            {
                strncpy(mem, value, sizeof(mem));
            }
            else if (strncmp(field, "Threads", 8) == 0)
            {
                strncpy(threads, value, sizeof(threads) - 1);
            }
            // Check if this is even a user's process
            else if (strncmp(field, "Uid", 4) == 0)
            {
                owner_est = 1;
                if (strtol(value, NULL, 10) != user_id)
                {
                    fclose(proc_file);
                    return 1;
                }
            }
        }
    }

    // Only print if an owner was established (and matches given UID)
    if (owner_est == 1)
        printf("%-7s %-7s %-20s %-15s %-12s %-4s\n", pid_str, ppid, name, state, mem, threads);

    fclose(proc_file);

    return 0;
}


/**
 * @brief Print selected status fields for a process thread.
 *
 * @param user_id UID whose thread data may be displayed.
 * @param pid Process ID that owns the thread.
 * @param tid Thread ID to inspect.
 * @return Zero on success, or -1 if the thread is unreadable or not owned
 *         by @p user_id.
 */
static int print_thread_status(uid_t user_id, long pid, long tid)
{  
    // Create file path to /proc/pid/task/tid/status
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/task/%ld/status", pid, tid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        perror("Invalid /proc/<pid>/task/<tid>/status path");
        return -1;
    }
    
    // Open proc's status file
    FILE *proc_file = fopen(path, "r");
    if (proc_file == NULL)
    {
        perror("Could not open /proc/<pid>/task/<tid>/status for some thread");
        return -1;
    }

    // Parse /proc/PID/task/tid/status fields
    char buffer[4096];
    char field[36];
    char value[36];

    char name[24];
    strncpy(name, "N/A", 4);
    char tid_str[24];
    strncpy(tid_str, "N/A", 4);
    char state[24];
    strncpy(state, "N/A", 4);

    while (fgets(buffer, sizeof(buffer), proc_file) != NULL)
    {
        int scan_ret = sscanf(buffer, "%35[^:]: %35[^, \n]", field, value);
        if (scan_ret == 2)
        {
            if (strncmp(field, "Name", 5) == 0)
            {
                strncpy(name, value, sizeof(name));
            }
            else if (strncmp(field, "Pid", 4) == 0)
            {
                strncpy(tid_str, value, sizeof(tid_str));
            }
            else if (strncmp(field, "State", 6) == 0)
            {
                strncpy(state, value, sizeof(state));
            }
            // Check if this is even a user's process
            else if (strncmp(field, "Uid", 4) == 0)
            {
                if (strtol(value, NULL, 10) != user_id)
                {
                    fclose(proc_file);
                    return -1;
                }
            }
        }
    }

    printf("%-7s %-20s %-15s\n", tid_str, name, state);

    fclose(proc_file);

    return 0;

}


/**
 * @brief Print the command-line arguments from /proc/<PID>/cmdline.
 *
 * @param pid Process ID to inspect.
 * @return Zero on success, or -1 if /proc/<PID>/cmdline cannot be read.
 */
static int print_proc_cmdline(uid_t user_id, long pid)
{
    if (user_owns_pid(user_id, pid) == false)
    {
        printf("You don't own PID %ld\n", pid);
        return -1;
    }

    // Create file path to /proc/pid/cmdline
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/cmdline", pid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        perror("Invalid /proc/<pid>/cmdline path");
        return -1;
    }
    
    // Open proc's status file
    FILE *proc_file = fopen(path, "r");
    if (proc_file == NULL)
    {
        perror("Could not open /proc/PID/cmdline for some process");
        return -1;
    }

    // Print each byte at a time and separate fields with newline
    // instead of NULL
    char file_char;
    while (fread(&file_char, sizeof(char), 1, proc_file) != 0)
    {
        if (file_char == '\0')
        {
            printf("\n");
        }
        else
        {
            printf("%c", file_char);
        }
    }

    fclose(proc_file);
    return 0;

}


/**
 * @brief Print the memory mappings from /proc/<PID>/maps.
 *
 * @param pid Process ID to inspect.
 * @return Zero on success, or -1 if /proc/<PID>/maps cannot be read.
 */
static int print_proc_maps(uid_t user_id, long pid)
{
    if (user_owns_pid(user_id, pid) == false)
    {
        printf("You don't own PID %ld\n", pid);
        return -1;
    }

    // Create file path to /proc/pid/maps
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/maps", pid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        perror("Invalid /proc/<pid>/maps path");
        return -1;
    }
    
    // Open proc's status file
    FILE *proc_file = fopen(path, "r");
    if (proc_file == NULL)
    {
        perror("Could not open /proc/PID/maps for some process");
        return -1;
    }

    printf("address                   perms offset  dev   inode                       pathname\n");
    char buffer[4096];

    while (fgets(buffer, sizeof(buffer), proc_file) != NULL)
    {
        printf("%s", buffer);
    }

    fclose(proc_file);
    return 0;

}


/**
 * @brief Print a process's open file descriptor numbers and targets.
 *
 * @param user_id UID that must own the process.
 * @param pid Process ID whose descriptors should be listed.
 * @return Zero on completion, or -1 if the process cannot be inspected.
 */
static int print_proc_fd(uid_t user_id, long pid)
{
    if (user_owns_pid(user_id, pid) == false)
    {
        printf("You don't own PID %ld\n", pid);
        return -1;
    }

    // Create path to /proc/pid/fd 
    char path[128];
    int n = snprintf(path, sizeof(path), "/proc/%ld/fd", pid);
    if (n < 0 || (size_t)n >= sizeof(path))
    {
        perror("Invalid /proc/<pid>/fd path");
        return -1;
    }

    // Open /proc/pid/fd directory
    DIR *dir = opendir(path);
    if (dir == NULL) {
        perror("opendir /proc/PID/fd");
        return -1;
    }

    for (;;) {
        errno = 0;  /* Reset immediately before each readdir call. */
        struct dirent *entry = readdir(dir);
        if (entry == NULL) 
        {
            if (errno != 0) perror("readdir /proc");
            break;
        }
        // If dir is a numerical fd
        if (digits_only(entry->d_name))
        {   
            // Extract fd number from dentry name
            long fd_num = strtol(entry->d_name, NULL, 10);
            printf("FD Num: %ld\n", fd_num);

            // Specify fd symlink
            char link_path[128];
            int n = snprintf(link_path, sizeof(link_path), "/proc/%ld/fd/%ld", pid, fd_num);
            if (n < 0 || (size_t)n >= sizeof(link_path))
            {
                perror("Invalid /proc/<pid>/fd path");
                break;
            }

            // Read symlink path
            char target[4096];
            ssize_t chars = readlink(link_path, target, sizeof target - 1);

            if (chars == -1) 
            {
                printf("Could not access fd symlink: %s\n", link_path);
            } 
            else 
            {
                // Print target name
                target[chars] = '\0';
                printf("FD Link: %s", target);

                // Handle truncation
                if (chars == sizeof(target) - 1)
                {
                    printf("...");
                }

                printf("\n");
            }

        }
    }

    if (closedir(dir) == -1) perror("closedir");

    return 0;

}


/**
 * @brief Print status information for every process owned by a UID.
 *
 * Numeric directory entries in /proc are sorted by PID before they are
 * displayed.
 *
 * @param user_id UID whose process information should be displayed.
 */
static void print_user_pid_statuses(uid_t user_id)
{
    // Open /proc directory
    DIR *dir = opendir("/proc");
    if (dir == NULL) {
        perror("opendir /proc");
        return;
    }

    // List of PIDs to be sorted and printed
    int capacity = 128;
    long *pid_arr = NULL;
    long *tmp_ptr = NULL;
    int num_procs = 0;

    // Initial PID array allocation
    pid_arr = malloc(capacity * sizeof(long));
    if (pid_arr == NULL)
    {
        perror("Could not allocate PID array");
        return;
    }

    // Look only for numerical directory entries in /proc
    for (;;) {
        errno = 0;  /* Reset immediately before each readdir call. */
        struct dirent *entry = readdir(dir);
        if (entry == NULL) 
        {
            if (errno != 0) perror("readdir /proc");
            break;
        }
        // If dir is a PID
        if (digits_only(entry->d_name))
        {
            num_procs++;
            
            // Expand PID list if needed
            if (num_procs >= capacity)
            {
                capacity *= 2;
                tmp_ptr = realloc(pid_arr, capacity * sizeof(long));
                if (tmp_ptr == NULL)
                {
                    perror("Could not allocate PID array");
                    if (pid_arr != NULL)
                    {
                        free(pid_arr);
                    }
                    return;
                }
                else
                {
                    pid_arr = tmp_ptr;
                }
            }
            
            // Add to PID list
            long pid = strtol(entry->d_name, NULL, 10);
            pid_arr[num_procs -1] = pid;

        }
    }
    if (closedir(dir) == -1) perror("closedir");

    // Sorting the PID array w/ num_procs entries of longs
    qsort(pid_arr, num_procs, sizeof(long), comp_ints);

    
    // Print PID info from sorted list
    int error = 0;
    int printed_procs = 0;
    int print_return = 0;

    for (int i = 0; i < num_procs; i++)
    {
        print_return = print_proc_status(user_id, pid_arr[i]);
        if (print_return == -1) // File open failed
        {
            error = 1;
        }
        else if (print_return == 0)
        {
            printed_procs++;
            if (printed_procs == 30) 
            {
                printf("More processes not shown...\n");
                goto exit;
            }
        }
    }


exit:
    if (error == 1)
    {
        printf("Error opening /proc/<PID>/status for some PID\n");
    }

    printf("\nProcesses Shown: %d\n", printed_procs);
    printf("Press Enter to pause and give a command\n");

    free(pid_arr);
}


/**
 * @brief Print the tasks belonging to a process.
 *
 * @param user_id UID whose thread information may be displayed.
 * @param pid Process ID whose tasks should be inspected.
 */
static void print_proc_tasks(uid_t user_id, long pid)
{
    char pid_path[64];
    snprintf(pid_path, 64, "/proc/%ld/task", pid);

    // Open /proc/PID/task directory
    DIR *dir = opendir(pid_path);
    if (dir == NULL) {
        perror("opendir /proc");
        return;
    }

    printf("TID     NAME                 STATE\n");

    for (;;)
    {
        errno = 0;  /* Reset immediately before each readdir call. */
        struct dirent *entry = readdir(dir);
        if (entry == NULL) 
        {
            if (errno != 0) perror("readdir /proc");
            break;
        }

        // If dentry is numerical, it's a thread ID
        if (digits_only(entry->d_name))
        {
            print_thread_status(user_id, pid, strtol(entry->d_name, NULL, 10));
        }

    }
    if (closedir(dir) == -1) perror("closedir");

}


/**
 * @brief Check whether a PID is present in /proc.
 *
 * @param pid Process ID to search for.
 * @return true if @p pid has a directory under /proc, otherwise false.
 */
bool pid_in_proc(long pid)
{
    bool retval = false;

    // Open /proc directory
    DIR *dir = opendir("/proc");
    if (dir == NULL) 
    {
        perror("opendir /proc");
        return false;
    }

    for (;;)
    {
        errno = 0;  /* Reset immediately before each readdir call. */
        struct dirent *entry = readdir(dir);
        if (entry == NULL) 
        {
            if (errno != 0) perror("readdir /proc");
            break;
        }
        // If dir is a PID
        if (digits_only(entry->d_name))
        {
            // If PID dir matches requested PID
            long pid_dir = strtol(entry->d_name, NULL, 10);
            if (pid_dir == pid)
            {
                retval = true;;
                break;
            }
        }
    }
    if (closedir(dir) == -1) perror("closedir");

    return retval;
}


/**
 * @brief Print live process-monitor information for the current user.
 */
void print_user_procs(void)
{
    uid_t user_id = getuid();

    // Get system time
    time_t now = time(NULL);
    struct tm *local_tm = localtime(&now);
    char buffer[100];
    strftime(buffer, sizeof(buffer), "%H:%M:%S", local_tm);

    // Print header
    printf("\nprocmon | UID: %d | Updated: ", user_id);
    printf("%s", buffer);
    printf(" | Refresh: 2 s\n");
    print_status_header();

    // Print user-process information
    print_user_pid_statuses(user_id);

}


/**
 * @brief Display selected status information for one PID.
 *
 * @param user_id UID allowed to view the process.
 * @param pid Process ID to inspect.
 */
void print_pid_status(uid_t user_id, long pid)
{
    if (pid_in_proc(pid))
    {
        // Print select info in /proc/PID/status
        print_status_header();
        print_proc_status(user_id, pid);
    }
    else
    {
        printf("PID %ld not in /proc\n", pid);
    }

}


/**
 * @brief Display selected stat information for one PID.
 *
 * @param user_id UID allowed to view the process.
 * @param pid Process ID to inspect.
 */
void print_pid_stat(uid_t user_id, long pid)
{
    if (pid_in_proc(pid))
    {
        // Print select info in /proc/PID/stat
        //print_status_header();
        print_proc_stat(user_id, pid);
    }
    else
    {
        printf("PID %ld not in /proc\n", pid);
    }

}


/**
 * @brief Display command-line information for one PID.
 *
 * @param pid Process ID to inspect.
 */
void print_pid_cmdline(uid_t user_id, long pid)
{
    if (pid_in_proc(pid))
    {
        print_proc_cmdline(user_id, pid);
    }
    else
    {
        printf("PID %ld not in /proc\n", pid);
    }
}


/**
 * @brief Display memory mappings for one PID.
 *
 * @param pid Process ID to inspect.
 */
void print_pid_maps(uid_t user_id, long pid)
{
    if (pid_in_proc(pid))
    {
        print_proc_maps(user_id, pid);
    }
    else
    {
        printf("PID %ld not in /proc\n", pid);
    }
}


/**
 * @brief Display the open file descriptors for a process.
 *
 * @param user_id UID allowed to inspect the process.
 * @param pid Process ID to inspect.
 */
void print_pid_fd(uid_t user_id, long pid)
{
    if (pid_in_proc(pid))
    {
        print_proc_fd(user_id, pid);
    }
    else
    {
        printf("PID %ld not in /proc\n", pid);
    }
}


/**
 * @brief Display task and thread information for one PID.
 *
 * @param user_id UID allowed to view the process.
 * @param pid Process ID whose tasks should be inspected.
 */
void print_pid_tasks(uid_t user_id, long pid)
{
    if (pid_in_proc(pid))
    {
        print_proc_tasks(user_id, pid);
    }
    else
    {
        printf("PID %ld not in /proc\n", pid);
    }
}


/**
 * @brief Print CPU information from /proc/cpuinfo.
 *
 * Reads and writes the contents of /proc/cpuinfo to standard output.
 */
void print_cpu_info()
{
    // Open cpuinfo file
    FILE *cpu_file = fopen("/proc/cpuinfo", "r");
    if (cpu_file == NULL)
    {
        perror("Could not open /proc/cpuinfo");
        return;
    }


    // Read and output /proc/cpuinfo 4KB at a time
    char buffer[4096];
    int chars_read = 0;
    
    while ((chars_read = fread(buffer, sizeof(char), sizeof(buffer), cpu_file)) > 0)
    {
        fwrite(buffer, 1, chars_read, stdout);
    }

    fclose(cpu_file);

}


/**
 * @brief Print memory information from /proc/meminfo.
 */
void print_mem_info()
{
    // Open meminfo file
    FILE *mem_file = fopen("/proc/meminfo", "r");
    if (mem_file == NULL)
    {
        perror("Could not open /proc/meminfo");
        return;
    }


    // Read and output /proc/meminfo 4KB at a time
    char buffer[4096];
    int chars_read = 0;
    
    while ((chars_read = fread(buffer, sizeof(char), sizeof(buffer), mem_file)) > 0)
    {
        fwrite(buffer, 1, chars_read, stdout);
    }

    fclose(mem_file);
}


/**
 * @brief Print system uptime and CPU idle time from /proc/uptime.
 */
void print_uptime_info()
{
    // Open uptime file
    FILE *uptime_file = fopen("/proc/uptime", "r");
    if (uptime_file == NULL)
    {
        perror("Could not open /proc/uptime");
        return;
    }

    long uptime = 0; // seconds
    long idle = 0;   // seconds

    char buffer[64];
    char up_buf[32];
    char idle_buf[32];
    int chars_read = 0;

    // Read in file and parse the two floats
    if ((chars_read = fread(buffer, sizeof(char), sizeof(buffer), uptime_file)) > 0)
    {
        if (sscanf(buffer, " %31s %31s ", up_buf, idle_buf) == 2)
        {
            uptime = strtol(up_buf, NULL, 10); // Truncates float
            idle = strtol(idle_buf, NULL, 10);

            printf("CPU Uptime: ");
            print_formatted_seconds(uptime);
            printf("Acc. CPU Idle Time: ");
            print_formatted_seconds(idle);
        }
        else
        {
            perror("Could not parse /proc/uptime");
        }
    }

    fclose(uptime_file);
}