#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/wait.h>

#define TYPE_F 1L
#define TYPE_G 2L

struct message {
    long mtype;
    int  value;
};

/* Функції, які змінює викладач */
int f(int x) {
    return x > 10;
}

int g(int x) {
    while(1) {}
}

int main(void) {
    int x;

    printf("Введіть x: ");
    fflush(stdout);
    if (scanf("%d", &x) != 1) {
        fprintf(stderr, "Помилка вводу.\n");
        return 1;
    }

    int qid = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
    if (qid == -1) {
        perror("msgget");
        return 1;
    }

    pid_t pid_f = fork();
    if (pid_f == -1) {
        perror("fork");
        msgctl(qid, IPC_RMID, NULL);
        return 1;
    }
    if (pid_f == 0) {
        struct message m = { TYPE_F, f(x) };
        msgsnd(qid, &m, sizeof(m.value), 0);
        _exit(0);
    }

    pid_t pid_g = fork();
    if (pid_g == -1) {
        perror("fork");
        kill(pid_f, SIGKILL);
        msgctl(qid, IPC_RMID, NULL);
        return 1;
    }
    if (pid_g == 0) {
        struct message m = { TYPE_G, g(x) };
        msgsnd(qid, &m, sizeof(m.value), 0);
        _exit(0);
    }

    int got_f = 0, got_g = 0;
    int val_f = 0, val_g = 0;
    int result = 0;
    int decided = 0, aborted = 0, ask = 1;
    time_t last_ask = time(NULL);

    while (!decided && !aborted) {
        struct message m;
        ssize_t r = msgrcv(qid, &m, sizeof(m.value), 0, IPC_NOWAIT);

        if (r >= 0) {
            if (m.mtype == TYPE_F) { got_f = 1; val_f = m.value; }
            else if (m.mtype == TYPE_G) { got_g = 1; val_g = m.value; }

            if ((got_f && val_f == 0) || (got_g && val_g == 0)) {
                result = 0;
                decided = 1;
            } else if (got_f && got_g) {
                result = (val_f != 0) && (val_g != 0);
                decided = 1;
            }
        } else if (errno == ENOMSG) {
            if (ask && time(NULL) - last_ask >= 10) {
                int choice;
                printf("\nОбчислення ще тривають. Оберіть:\n"
                       "  1) продовжити\n"
                       "  2) припинити\n"
                       "  3) продовжити, більше не перепитувати\n> ");
                fflush(stdout);
                if (scanf("%d", &choice) == 1) {
                    if (choice == 2) aborted = 1;
                    else if (choice == 3) ask = 0;
                }
                last_ask = time(NULL);
            }
            usleep(100000);
        } else {
            perror("msgrcv");
            break;
        }
    }

    kill(pid_f, SIGKILL);
    kill(pid_g, SIGKILL);
    waitpid(pid_f, NULL, 0);
    waitpid(pid_g, NULL, 0);
    msgctl(qid, IPC_RMID, NULL);

    if (aborted)
        printf("Обчислення припинено користувачем.\n");
    else
        printf("f(%d) && g(%d) = %s\n", x, x, result ? "true (1)" : "false (0)");

    return 0;
}
