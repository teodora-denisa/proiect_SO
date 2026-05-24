#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/stat.h>

static pid_t hub_mon_pid = -1;

// HUB_MON
static void run_hub_mon(void)
{
  int pfd[2];
  if (pipe(pfd) == -1)
    {
      perror("pipe");
      _exit(1);
    }
  
  pid_t pid = fork();
  if (pid == -1)
    {
      perror("fork");
      _exit(1);
    }
  
  if (pid == 0)
    {
      // child = monitor 
      close(pfd[0]);
      
      char fd_str[16];
      snprintf(fd_str, sizeof(fd_str), "%d", pfd[1]);
      setenv("MSG_FD", fd_str, 1);
      
      execl("./monitor_reports", "monitor_reports", NULL);
      
      perror("exec monitor");
      _exit(1);
    }
    
  
  // hub_mon 
  close(pfd[1]);
  printf("[hub_mon] started (monitor PID %d)\n", pid);
  
  char buf[512];
  FILE *f = fdopen(pfd[0], "r");
  if (!f)
    {
      perror("fdopen");
      _exit(1);
    }
  
  while (fgets(buf, sizeof(buf), f))
    {
        printf("[monitor] %s", buf);
        fflush(stdout);
        
        if (strncmp(buf, "EXIT:", 5) == 0)
            break;
    }
    printf("[hub_mon] monitor has ended\n");
    fflush(stdout);
    fclose(f);

    waitpid(pid, NULL, 0);
    _exit(0);
}

// START MONITOR 
static void cmd_start_monitor(void)
{
  unlink(".monitor_pid");
  if (hub_mon_pid != -1 && kill(hub_mon_pid, 0) == 0)
    {
      printf("[hub] monitor already running\n");
      return;
    }
  
  pid_t pid = fork();
  if (pid == -1)
    {
      perror("fork");
      return;
    }
  if (pid == 0)
    {
      run_hub_mon();
      _exit(0);
    }
  hub_mon_pid = pid;
  printf("[hub] hub_mon started (PID %d)\n", pid);
}

// SCORES 
static void cmd_calculate_scores(char *district)
{
  int pfd[2];
  if (pipe(pfd) == -1)
    {
      perror("pipe");
      return;
    }
  
  pid_t pid = fork();
  if (pid == -1)
    {
      perror("fork");
      return;
    }
  
  if (pid == 0)
    {
      close(pfd[0]);
      dup2(pfd[1], STDOUT_FILENO);
      close(pfd[1]);
      
      execl("./scorer", "scorer", district, NULL);
      
      perror("exec scorer");
      _exit(1);
    }
  
  close(pfd[1]);
  
  FILE *f = fdopen(pfd[0], "r");
  if (!f)
    {
      perror("fdopen");
      return;
    }
  
  char line[256];
  printf("\n--- %s ---\n", district);
  while (fgets(line, sizeof(line), f))
    {
      printf("%s", line);
    }
  
  fclose(f);
  waitpid(pid, NULL, 0);
}

//  MAIN 
int main(void)
{
  char cmd[256];
  printf("city_hub ready\n");
  while (1)
    {
      printf("hub> ");
      fflush(stdout);
      
      if (!fgets(cmd, sizeof(cmd), stdin))
	break;
      cmd[strcspn(cmd, "\n")] = 0;
      if (strcmp(cmd, "quit") == 0)
      {
       if (hub_mon_pid > 0)
         {
          printf("[hub] stopping monitor...\n");

          kill(hub_mon_pid, SIGINT);
          waitpid(hub_mon_pid, NULL, 0);
        
        }

	break;
      }
      if (strcmp(cmd, "start_monitor") == 0)
        {
	  cmd_start_monitor();
        }
      else if (strncmp(cmd, "calculate_scores", 16) == 0)
        { 
          char *district = strtok(cmd + 16, " \t");
          while (district != NULL)
            {
              cmd_calculate_scores(district);
              district = strtok(NULL, " \t");
            }
        }
      else
        {
	  printf("unknown command\n");
        }
    }
  
  return 0;
}
