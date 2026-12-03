# Testing

# Section 14 Workload Tests

![Live Workloads](./workloads_test_live.png)

**Note that the PIDs change as tests are run multiple times**

## Workload 1 - sleep_threads

### Observed Values

| Observation | Value |
|---------|---------|
| Process State | S |
| Thread Count | 4 |
| Main Thread TID | 111088 |

### tasks Output

```
TID     NAME                 STATE
111088  sleep_threads        S
111092  sleep_threads        S
111093  sleep_threads        S
111094  sleep_threads        S
```

### Required Explanation

Why are there four threads when only three workers are created?

> The process itself is listed as a thread as well. The PID is the same as the main thread's TID.

---

## Workload 2 - cpu_threads

### Initial stat Output

```
procmon> stat 115361
==========================================================================
Process Name: cpu_threads
PID: 115361
State: S
PPID: 115357
CPU Time: 47.290000
Priority: 20
Nice: 0
Num Threads: 3
Start Time: 3207910
```

### Second stat Output

```
procmon> stat 115361
==========================================================================
Process Name: cpu_threads
PID: 115361
State: S
PPID: 115357
CPU Time: 61.760000
Priority: 20
Nice: 0
Num Threads: 3
Start Time: 3207910
```

### CPU Time Growth

`61.76 - 47.29 = 14.47 sec`

### tasks Output

```
TID     NAME                 STATE
112358  cpu_threads          S
112364  cpu_threads          R
112365  cpu_threads          R
```

### Required Explanation

Why is the process state potentially misleading?

> The main process thread can be sleeping while child threads work.

---

## Workload 3 - memory_threads

### RSS Comparison

| Program | RSS (KiB) |
|---------|---------|
| sleep_threads | 1536 |
| memory_threads | 34432 |

### maps Observation

```
procmon> maps 116766
...
7d6429fff000-7d642c021000 rw-p 00000000 00:00 0
```

> Address Range: 33,693,696 Bytes

### fd Observation

```
procmon> fd 117604
==========================================================================
FD Num: 0
FD Link: /dev/null
FD Num: 1
FD Link: /tmp/proc-lab.2QgCbn/memory_threads.log
FD Num: 2
FD Link: /tmp/proc-lab.2QgCbn/memory_threads.log
FD Num: 3
FD Link: /tmp/#36942 (deleted)
```

### Required Explanation

Why does the deleted temporary file continue to work?

> The name is removed, but the inode still exists. Thus, while a process has the file open, it is accessible.

---

## Workload 4 - two_files

### fd Output

```
procmon> fd 119268
==========================================================================
FD Num: 0
FD Link: /dev/null
FD Num: 1
FD Link: /tmp/proc-lab.8CWrAI/two_files.log
FD Num: 2
FD Link: /tmp/proc-lab.8CWrAI/two_files.log
FD Num: 3
FD Link: /mnt/c/Users/griff/Desktop/MSU/CSCI 460/assign03_procmon/examples/proc_lab_examples/first.txt
FD Num: 4
FD Link: /mnt/c/Users/griff/Desktop/MSU/CSCI 460/assign03_procmon/examples/proc_lab_examples/second.txt
```

### Logged Descriptor Numbers

```bash
cat /tmp/proc-lab.8CWrAI/two_files.log 
```
```
two_files PID=119268
first.txt  -> descriptor 3
second.txt -> descriptor 4
Keeping both files open for 240 seconds.
```

### Required Explanation

Why do worker threads have access to files they did not open?

> All threads in a process share one descriptor table.

---

## Workload 5 - Standard Streams

### Directly Executed Process

Launcher Terminal:
```bash
./two_files 60
```

```
procmon> fd 122942
==========================================================================
FD Num: 0
FD Link: /dev/pts/2
FD Num: 1
FD Link: /dev/pts/2
FD Num: 2
FD Link: /dev/pts/2
FD Num: 3
FD Link: /mnt/c/Users/griff/Desktop/MSU/CSCI 460/assign03_procmon/examples/proc_lab_examples/first.txt
FD Num: 4
FD Link: /mnt/c/Users/griff/Desktop/MSU/CSCI 460/assign03_procmon/examples/proc_lab_examples/second.txt
```

### Launcher Terminal's Bash Process

`$$ = 107464`

```
procmon> fd 107464
==========================================================================
FD Num: 0
FD Link: /dev/pts/2
FD Num: 1
FD Link: /dev/pts/2
FD Num: 2
FD Link: /dev/pts/2
FD Num: 7
FD Link: /dev/ptmx
FD Num: 255
FD Link: /dev/pts/2
```

### Required Explanation

What changed and why?

> When launching the two_files program on its own, FD 0,1,2 all point to /dev/pts/2, which 
> is the where the bash shell that launched the program is attached.

---

## Workload 6 - cmdline Verification

```
procmon> cmdline 121255
==========================================================================
./sleep_threads
240

procmon> cmdline 121256
==========================================================================
./cpu_threads
240

procmon> cmdline 121257
==========================================================================
./memory_threads
240

procmon> cmdline 121258
==========================================================================
./two_files
240
```

---

## Workload 7 - Process Termination

### Observations

![Processes Stop](./workloads_test_stop.png)

Here, it can be seen that running `tasks 121258` (two_files) yields an output. Then, `Ctrl+C` is entered on the launcher terminal. A subsequent call to `tasks 121258` indicates that the PID does not exist. The monitor is still running.

---

# Conceptual Questions

## 1. Why can a readable /proc file report a file size of zero?

> /proc is a virtual file system that usually doesn't store anything on-disk.

---

## 2. How does a FILE* differ from an integer file descriptor?

> FILE* provides wrapping around an integer file descriptor for buffered access.

---

## 3. Why can a process disappear after readdir() succeeds?

> `readdir()` returns a pointer to a dirent structure. The dirent structure could get deleted before using the pointer.

---

## 4. Why is cmdline different from an ordinary line-oriented text file?

> Each command line argument is only null-separated in the file, *not* space-separated.

---

## 5. How do PID, TID, and thread-group ID relate?

> PID: process-specific ID
> TID: thread's ID within a process (main thread's TID = PID)
> TgID: ID of the group of threads for a proc. (TgID = PID)

---

## 6. Why is accumulated CPU time not CPU utilization percentage?

> Acc. CPU time is the amount of time a process has spent executing instructions.
> It doesn't indicate what percentage of some time frame it has been executing.

---

## 7. Why should the monitor inspect descriptor links instead of reading their targets?

> You could accidentally overwrite or prematurely read from them.


# Limitations

- Some directories such as `/proc/<systemd>/stat` and `/proc/<systemd>/fd` are not accessible
- Procmon's VmRSS increases every live refresh. I can't find the issue. Valgrind finds no leaks.