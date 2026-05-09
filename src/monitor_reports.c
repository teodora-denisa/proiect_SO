#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <signal.h>

#define PID_FILE ".monitor_pid"

// Handler pentru SIGUSR1: un raport nou a fost adaugat
void handle_sigusr1(int signo) {
    char msg[] = "[monitor] SIGUSR1 received: a new report was added!\n";
    write(STDOUT_FILENO, msg, sizeof(msg) - 1);
}

// Handler pentru SIGINT: programul se termina
void handle_sigint(int signo) {
    char msg[] = "\n[monitor] SIGINT received. Shutting down...\n";
    write(STDOUT_FILENO, msg, sizeof(msg) - 1);

    // Stergem fisierul .monitor_pid
    unlink(PID_FILE);

    char bye[] = "[monitor] .monitor_pid deleted. Goodbye!\n";
    write(STDOUT_FILENO, bye, sizeof(bye) - 1);
    _exit(0);
}

int main() {
    // Pas 1: scriem PID-ul nostru in .monitor_pid
    int fd = open(PID_FILE, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("open .monitor_pid");
        return 1;
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%d\n", getpid());
    write(fd, buf, strlen(buf));
    close(fd);

    printf("monitor_reports started (PID %d)\n", getpid());
    printf("Waiting for signals... (SIGUSR1 = new report, SIGINT = exit)\n");

    // Pas 2: instalam handlere cu sigaction (NU signal(), conform cerintei)
    struct sigaction sa;

    // Handler SIGUSR1
    sa.sa_handler = handle_sigusr1;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &sa, NULL);

    // Handler SIGINT
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;   
    sigaction(SIGINT, &sa, NULL);

    // Pas 3: asteptam semnale la infinit
    while (1) {
        pause();
    }
    return 0;
}
