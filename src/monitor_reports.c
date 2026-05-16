#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <signal.h>

#define PID_FILE ".monitor_pid"

static int out_fd = STDOUT_FILENO;

static void write_msg(const char *type, const char *text)
{
  char buf[256];
  int len = snprintf(buf, sizeof(buf), "%s:%s\n", type, text);
  
  if (len > 0)
    {
      write(out_fd, buf, len);
    }
}

static void handle_sigusr1(int signo)
{
  (void)signo;
  write_msg("REPORT", "SIGUSR1 received: a new report was added");
}

static void handle_sigint(int signo)
{
  (void)signo;
  write_msg("EXIT", "SIGINT received. Shutting down");
  unlink(PID_FILE);
  _exit(0);
}

int main(void)
{
  // daca exista MSG_FD -> scriem in pipe
  const char *fd_env = getenv("MSG_FD");
  
  if (fd_env != NULL)
    {
      int fd = atoi(fd_env);
      if (fd > 2)
        {
	  out_fd = fd;
        }
    }

  // verificam daca exista deja monitor 
  int pid_fd = open(PID_FILE, O_RDONLY);
  if (pid_fd != -1)
    {
      char pidbuf[32];
      memset(pidbuf, 0, sizeof(pidbuf));
      ssize_t n = read(pid_fd, pidbuf, sizeof(pidbuf) - 1);
      close(pid_fd);
      
      if (n > 0)
        {
	  pid_t existing_pid = atoi(pidbuf);
	  if (existing_pid > 0 && kill(existing_pid, 0) == 0)
            {
	      char errmsg[128];
	      snprintf(errmsg, sizeof(errmsg), "another monitor already running with PID %d", existing_pid);
	      write_msg("ERROR", errmsg);
	      if (out_fd > 2)
                {
		  close(out_fd);
                }
	      return 1;
            }
        }
    }

  // scriem PID-ul nostru 
  pid_fd = open(PID_FILE, O_WRONLY | O_CREAT | O_TRUNC,	0644);
  
  if (pid_fd == -1)
    {
      write_msg("ERROR", "cannot create .monitor_pid");
      return 1;
    }
  
  char pidstr[32];
  snprintf(pidstr, sizeof(pidstr), "%d", getpid());
  write(pid_fd, pidstr, strlen(pidstr));
  close(pid_fd);
  
  write_msg("INFO", "monitor started");
  write_msg("INFO", "waiting for signals");
  
  // sigaction 
  struct sigaction sa;
  
  sa.sa_handler = handle_sigusr1;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESTART;
  
  if (sigaction(SIGUSR1, &sa, NULL) == -1)
    {
      perror("sigaction SIGUSR1");
      return 1;
    }
  
  sa.sa_handler = handle_sigint;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;

  if (sigaction(SIGINT, &sa, NULL) == -1)
    {
      perror("sigaction SIGINT");
      return 1;
    }
  
  while (1)
    {
      pause();
    }
  return 0;
}
