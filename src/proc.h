#ifndef PROC_H
#define PROC_H

void print_user_procs(void);
void print_pid_status(uid_t user_id, long pid);
void print_pid_stat(uid_t user_id, long pid);
void print_pid_cmdline(uid_t user_id, long pid);
void print_pid_maps(uid_t user_id, long pid);
void print_pid_fd(uid_t user_id, long pid);
void print_pid_tasks(uid_t user_id, long pid);
void print_cpu_info();
void print_mem_info();
void print_uptime_info();

#endif