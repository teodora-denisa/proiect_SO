#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

typedef struct {
  int id;
  char inspector[50];
  float lat;
  float lon;
  char category[20];
  int severity;
  time_t timestamp;
  char description[100];
} Report;

// Structura simpla pentru inspector + scor 
typedef struct {
  char name[50];
  int score;
} Inspector;

int main(int argc, char *argv[])
{
  if (argc != 2)
    {
      fprintf(stderr, "Usage: scorer <district_id>\n");
      return 1;
    }
  
  const char *district = argv[1];
  
  // construim calea catre reports.dat 
  char path[256];
  snprintf(path, sizeof(path), "%s/reports.dat", district);

  // deschidem fisierul 
  int fd = open(path, O_RDONLY);
  if (fd == -1)
    {
      printf("DISTRICT:%s\n", district);
      printf("ERROR:cannot open reports.dat\n");
      printf("DONE\n");
      
      fflush(stdout);
      return 1;
    }
  
  // lista simpla de inspectori 
  Inspector inspectors[64];
  int inspector_count = 0;

  // citim rapoartele 
  Report r;
  while (read(fd, &r, sizeof(Report)) == sizeof(Report))
    {
      int found = 0;
      // cautam inspectorul 
      for (int i = 0; i < inspector_count; i++)
        {
	  if (strcmp(inspectors[i].name, r.inspector) == 0)
            {
	      inspectors[i].score += r.severity;
	      found = 1;
	      break;
            }
        }

      // daca inspectorul nu exista -> il adaugam 
      if (!found && inspector_count < 64)
        {
	  strcpy(inspectors[inspector_count].name, r.inspector);
	  inspectors[inspector_count].score = r.severity;

	  inspector_count++;
        }
    }
  close(fd);
  
  // trimitem rezultatele 
  printf("DISTRICT:%s\n", district);
  if (inspector_count == 0)
    {
      printf("INFO:no reports found\n");
    }
  else
    {
      for (int i = 0; i < inspector_count; i++)
        {
	  printf("INSPECTOR:%s:SCORE:%d\n", inspectors[i].name, inspectors[i].score);
        }
    }

  printf("DONE\n");
  fflush(stdout);
  return 0;
}
