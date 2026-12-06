#include <limits.h>
#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    if (argc != 2 && argc != 3) {
        fprintf(stderr, "用法：./tally A [通知管道]\n");
        return 1;
    }

    if (argc == 3) {
        printf("%s [PID %ld] 等待 %s 的通知\n",
               argv[1], (long)getpid(), argv[2]);
        fflush(stdout);

        FILE *notice = fopen(argv[2], "r");
        if (notice == NULL) {
            perror(argv[2]);
            return 1;
        }
        int message = fgetc(notice);
        fclose(notice);
        if (message == EOF) {
            fprintf(stderr, "管道关闭，未收到通知。\n");
            return 1;
        }
        printf("%s 收到通知，继续读计数\n", argv[1]);
    }

    FILE *file = fopen("total.txt", "r+");
    if (file == NULL) {
        perror("total.txt");
        return 1;
    }

    int count;
    if (fscanf(file, "%d", &count) != 1 || count < 0 || count == INT_MAX) {
        fprintf(stderr, "请先用 echo 0 > total.txt 初始化计数。\n");
        fclose(file);
        return 1;
    }

    printf("%s [PID %ld] 读到 %d，按 Enter 写回 %d\n",
           argv[1], (long)getpid(), count, count + 1);
    fflush(stdout);
    if (getchar() == EOF) {
        fclose(file);
        return 1;
    }

    rewind(file);
    int written = fprintf(file, "%d\n", count + 1);
    if (fclose(file) == EOF || written < 0) {
        perror("写入 total.txt");
        return 1;
    }
    printf("%s 写回 %d\n", argv[1], count + 1);
    return 0;
}

