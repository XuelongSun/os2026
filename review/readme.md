我们使用一个简单的例子，来体现所学的进程互斥，死锁等知识，使用的[`tally.c`](/review/tally.c)的核心逻辑：
```
tally(name, pipe_name = null) {
    if (pipe_name != null) {
        wait_for_notification(pipe_name);
    }

    int count = read_int("total.txt");
    print(name, "read", count, "— press Enter");
    wait_for_enter();

    write_int("total.txt", count + 1);
}
```

### 主线｜三个终端重现 C、B、A 的提交顺序

把三个终端标成 **A、C、B**：A 等通知，C 先持锁，B 更新后通知 A。

~~~bash
mkfifo notice
echo 0 > total.txt
~~~

| 启动顺序 | 在哪个终端执行 | 命令 | 先观察什么 |
| --- | --- | --- | --- |
| 1 | A | `./tally A notice` | A 提示等待 `notice` 的通知 |
| 2 | C | `flock total.txt ./tally C` | C 持锁读到 `0`，停在回车处 |
| 3 | B | `flock total.txt ./tally B && echo 1 > notice` | C 仍持锁，B 终端的 `flock` 在等锁，B 的读值提示还没出现 |

依次按 **C → B → A** 三个终端的 Enter。每次等到下一位的提示出现，再接着操作。

| 教学机时刻 | 动作 | 与课堂例子的对应现象 |
| --- | --- | --- |
| t=1 | 启动 A | A 因缺少通知而等待 |
| t=8–9 | 启动 C 再启动 B，暂缓按回车 | C 读到 `0` 并持锁，B 一侧等待文件锁 |
| t=10 | 在 C 按 Enter | C 写回 `1` 并退出。B 获锁后读到 `1` |
| t=11 | 在 B 按 Enter | B 写回 `2` 并退出，B 终端的 Bash 向管道发通知。A 打印“收到通知”，读到 `2` |
| t=13 | 在 A 按 Enter | A 写回 `3`，三份程序都结束。执行 `cat total.txt` 得到 `3` |

### 第一轮｜两次加一，最后只有 1

| 顺序 | 左终端 | 右终端 |
| --- | --- | --- |
| 1 | 执行 `./tally A`。看到 A 读到 `0` 后，暂时别按回车 | |
| 2 | A 仍在等待 | 执行 `./tally B`。看到 B 也读到 `0` 后，按回车，让 B 写回 `1` |
| 3 | 按回车。A 仍用自己刚才读到的 `0`，也写回 `1` | |
| 4 | 任一终端执行 `cat total.txt`，结果为 `1` | |

先让学生认出两个不同的 PID，再指出 A 等键盘输入时 B 可以完成处理。最后看 A、B 各自保存的旧值，解释一次更新是怎样丢失的。

### 第二轮｜用同一把文件锁，最后得到 2

两份程序都退出后，在左终端执行 `echo 0 > total.txt`。

| 顺序 | 左终端 | 右终端 |
| --- | --- | --- |
| 1 | 执行 `flock total.txt ./tally A`，停在 A 的读值提示 | |
| 2 | A 持锁，仍等回车 | 执行 `flock total.txt ./tally B`。这次先等待，暂时看不到 B 的读值 |
| 3 | 按回车。A 写回 `1` 并退出，锁释放 | B 随后启动并读到 `1`。按回车，B 写回 `2` |
| 4 | 任一终端执行 `cat total.txt`，结果为 `2` | |

两条 `flock` 命令都锁住 `total.txt`，然后才运行程序。锁保护**读取旧值到写回新值**的全过程。



### 第三轮｜B 写好以后，通过管道通知 A

两边都回到 Bash 提示符后，在左终端清零。命名管道可以沿用主线的 `notice`。尚未创建时先执行一次 `mkfifo notice`。

~~~bash
echo 0 > total.txt
~~~

左终端先运行下面这行。A 打印“等待 notice 的通知”，暂时停在管道操作上。

~~~bash
./tally A notice
~~~

右终端再运行下面这行，在 B 的读值提示处按 Enter。

~~~bash
flock total.txt ./tally B && echo 1 > notice
~~~

### 第四轮｜给左边加上 flock，形成循环等待

第三轮两份程序都退出后，在任一终端执行 `echo 0 > total.txt`。左终端这次先取锁，再进入等待管道的程序。

~~~bash
flock total.txt ./tally A notice
~~~

等 A 打印“等待 notice 的通知”，在右终端执行与第三轮相同的命令。

~~~bash
flock total.txt ./tally B && echo 1 > notice
~~~

此时左边已经持有文件锁，但等不到通知。右边停在 `flock` 上，B 还没机会开始读计数，右侧的 `echo` 也走不到。让学生画出这两条边。

~~~text
A            ── 等通知 ──→ 右侧流程
右侧的 flock  ── 等锁 ────→ A
~~~

- **互斥**。两边请求同一把排他文件锁。
- **请求并保持**。A 在保留文件锁的同时等待通知。
- **不可剥夺**。按这两段命令的正常流程，右边要等 A 释放，才能获得文件锁。
- **循环等待**。A 的下一步依赖右侧的通知；右侧的下一步依赖 A 放锁。一条边是等待事件，另一条边是等待资源。
