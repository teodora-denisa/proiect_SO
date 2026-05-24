#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>

//./city_manager --role manager --user teo --add_report timisoara


// Structura unui raport 
typedef struct {
  int id;
  char inspector[50];
  float lat, lon;
  char category[20];
  int severity;
  time_t timestamp;
  char description[100];
} Report;

// Helpere 

void permbits(mode_t m, char *s) {
  s[0] = (m & S_IRUSR) ? 'r' : '-';
  s[1] = (m & S_IWUSR) ? 'w' : '-';
  s[2] = (m & S_IXUSR) ? 'x' : '-';
  s[3] = (m & S_IRGRP) ? 'r' : '-';
  s[4] = (m & S_IWGRP) ? 'w' : '-';
  s[5] = (m & S_IXGRP) ? 'x' : '-';
  s[6] = (m & S_IROTH) ? 'r' : '-';
  s[7] = (m & S_IWOTH) ? 'w' : '-';
  s[8] = (m & S_IXOTH) ? 'x' : '-';
  s[9] = '\0';
}

// Verifica permisiunile unui fisier cu stat() si compara cu masca ceruta. 1 - are acces, 0 - nu are acces 
int has_perm(const char *fpath, mode_t bits) {
  struct stat st;
  if (stat(fpath, &st) == -1) { perror("stat"); return 0; }
  return (st.st_mode & bits) == bits;
}

// Scrie o linie in logged_district cu timestamp, rol si utilizator
void write_log(const char *zone, const char *role, const char *user, const char *action) {
  char lpath[150];
  snprintf(lpath, sizeof(lpath), "%s/logged_district", zone);
  
  if (!has_perm(lpath, S_IWUSR)) {
    printf("Permission denied (log write): %s not writable by owner\n", lpath);
    return;
  }
  int fd = open(lpath, O_WRONLY | O_APPEND);
  if (fd == -1) { perror("open log"); return; }
  
  char tbuf[64];
  time_t now = time(NULL);
  strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", localtime(&now));
  
  char line[300];
  snprintf(line, sizeof(line), "[%s] role=%s user=%s action=%s\n", tbuf, role ? role : "?", user ? user : "?", action);
  write(fd, line, strlen(line));
  close(fd);
}

// Creeaza sau actualizeaza symlink-ul active_reports-<zone> -> reports.dat
void make_symlink(const char *zone) {
  char lnk[150], tgt[150];
  snprintf(lnk, sizeof(lnk), "active_reports-%s", zone);
  snprintf(tgt, sizeof(tgt), "%s/reports.dat", zone);
  
  struct stat tmp;
  if (lstat(lnk, &tmp) == 0) unlink(lnk);
  
  if (symlink(tgt, lnk) == -1) perror("symlink");
  else printf("Symlink: %s -> %s\n", lnk, tgt);
}

// Verifica daca un symlink e dangling
void verify_symlink(const char *zone) {
  char lnk[150];
  snprintf(lnk, sizeof(lnk), "active_reports-%s", zone);
  
  struct stat lst;
  if (lstat(lnk, &lst) == -1) {
    printf("No symlink for: %s\n", zone); return;
  }
  if (S_ISLNK(lst.st_mode)) {
    struct stat st;
    if (stat(lnk, &st) == -1)
      printf("WARNING: dangling symlink: %s\n", lnk);
  }
}

// Functii AI-assisted: parse si match

/*
 * parse_condition – imparte "field:op:val" in 3 parti.
 * Generata cu ajutorul AI pe baza structurii Report.
 * Am verificat si corectat delimitatorul pentru value (strtok NULL).
 */
int parse_condition(const char *raw, char *field, char *op, char *value) {
  char buf[256];
    strncpy(buf, raw, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *p1 = strchr(buf, ':');
    if (!p1) return 0;

    char *p2 = strchr(p1 + 1, ':');
    if (!p2) return 0;

    *p1 = '\0';
    *p2 = '\0';

    strncpy(field, buf, 49);
    field[49] = '\0';

    strncpy(op, p1 + 1, 9);
    op[9] = '\0';

    strncpy(value, p2 + 1, 99);
    value[99] = '\0';

    return 1;
}

/*
 * match_condition – verifica daca Report satisface conditia.
 * Generata cu ajutorul AI; am adaugat helper-ul cmp_num pentru a evita
 * duplicarea if-urilor pentru fiecare operator.
 */
static int cmp_num(long long a, long long b, const char *op) {
  if (!strcmp(op, "==")) return a == b;
  if (!strcmp(op, "!=")) return a != b;
  if (!strcmp(op, "<"))  return a <  b;
  if (!strcmp(op, "<=")) return a <= b;
  if (!strcmp(op, ">"))  return a >  b;
  if (!strcmp(op, ">=")) return a >= b;
  return 0;
}

// Ajuta filtrarea
int match_condition(Report *r, const char *field, const char *op, const char *value) {
 if (!strcmp(field, "severity"))
    {
        return cmp_num(r->severity, atoi(value), op);
    }

    if (!strcmp(field, "timestamp"))
    {
        return cmp_num(r->timestamp, atol(value), op);
    }

    if (!strcmp(field, "category"))
    {
        if (!strcmp(op, "==")) return strcmp(r->category, value) == 0;
        if (!strcmp(op, "!=")) return strcmp(r->category, value) != 0;
    }

    if (!strcmp(field, "inspector"))
    {
        if (!strcmp(op, "==")) return strcmp(r->inspector, value) == 0;
        if (!strcmp(op, "!=")) return strcmp(r->inspector, value) != 0;
    }

    return 0;
}

// Citeste PID-ul monitorului
pid_t read_monitor_pid(void) {
  int fd = open(".monitor_pid", O_RDONLY);
  if (fd == -1) return -1;
  
  char buf[32];
  memset(buf, 0, sizeof(buf));
  ssize_t n = read(fd, buf, sizeof(buf) - 1);
  close(fd);
  
  if (n <= 0) return -1;
  
  pid_t pid = (pid_t)atoi(buf);
  if (pid <= 0) return -1;
  return pid;
}

void notify_monitor(const char *zone, const char *role, const char *user) {
  char lpath[150];
  snprintf(lpath, sizeof(lpath), "%s/logged_district", zone);
  
  char tbuf[64];
  time_t now = time(NULL);
  strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", localtime(&now));
  
  char line[300];
  
  pid_t mpid = read_monitor_pid();
  if (mpid == -1) {
    snprintf(line, sizeof(line), "[%s] role=%s user=%s action=notify_monitor STATUS=FAILED (no .monitor_pid or invalid PID)\n", tbuf, role ? role : "?", user ? user : "?");
    printf("Monitor not found (.monitor_pid missing or invalid)\n");
  } else {
    if (kill(mpid, SIGUSR1) == -1) {
      snprintf(line, sizeof(line), "[%s] role=%s user=%s action=notify_monitor STATUS=FAILED (kill errno=%d)\n", tbuf, role ? role : "?", user ? user : "?", errno);
      printf("Could not send SIGUSR1 to monitor (PID %d).\n", mpid);
    } else {
      snprintf(line, sizeof(line), "[%s] role=%s user=%s action=notify_monitor STATUS=OK (PID %d notified)\n", tbuf, role ? role : "?", user ? user : "?", mpid);
      printf("Monitor (PID %d) notified via SIGUSR1.\n", mpid);
    }
  }
 
  if (!has_perm(lpath, S_IWUSR)) {
    printf("Note: cannot write notify result to log (permission denied)\n");
    return;
  }
 
  int fd = open(lpath, O_WRONLY | O_APPEND);
  if (fd != -1) {
    write(fd, line, strlen(line));
    close(fd);
  }
}

// Verifica daca districtul exista si este director
int district_exists(const char *zone) {
    struct stat st;
    if (stat(zone, &st) == -1 || !S_ISDIR(st.st_mode)) {
        printf("District '%s' does not exist\n", zone);
        return 0;
    }
    return 1;
}

// Comenzi

// 1.ADD
int do_add(const char *zone, const char *role, const char *user) {
  if (strcmp(role, "manager") != 0) {
    printf("Permission denied: only manager can create a district\n");
    return 1;
  }

  if (district_exists(zone)) {
    printf("District '%s' already exists\n", zone);
    return 1;
}
  
  char p_dat[150], p_cfg[150], p_log[150];
  snprintf(p_dat, sizeof(p_dat), "%s/reports.dat", zone);
  snprintf(p_cfg, sizeof(p_cfg), "%s/district.cfg", zone);
  snprintf(p_log, sizeof(p_log), "%s/logged_district", zone);
  
  if (mkdir(zone, 0750) == -1) { perror("mkdir"); return 1; }
  
  int fd;
  fd = open(p_dat, O_CREAT | O_WRONLY, 0664);
  if (fd == -1) { perror("create reports.dat"); return 1; }
  close(fd);
  
  fd = open(p_cfg, O_CREAT | O_WRONLY, 0640);
  if (fd == -1) { perror("create district.cfg"); return 1; }
  write(fd, "2\n", 2);
  close(fd);
  
  fd = open(p_log, O_CREAT | O_WRONLY, 0644); close(fd);
  if (fd == -1) { perror("create logged_district"); return 1; }
  close(fd);
  
  if (chmod(zone, 0750) == -1) perror("chmod zone");
  if (chmod(p_dat, 0664) == -1) perror("chmod reports.dat");
  if (chmod(p_cfg, 0640) == -1) perror("chmod district.cfg");
  if (chmod(p_log, 0644) == -1) perror("chmod logged_district");

  make_symlink(zone);
  write_log(zone, role, user, "add_district");
  printf("District '%s' created.\n", zone);
  return 0;
}

// 2.LIST
int do_list(const char *zone, const char *role, const char *user) {
  char path[150];
  snprintf(path, sizeof(path), "%s/reports.dat", zone);

  if (!district_exists(zone)) return 1;
  
  if (!strcmp(role, "inspector") && !has_perm(path, S_IRGRP)) {
    printf("Permission denied: inspector cannot read reports.dat\n"); return 1;
  }
  if (!strcmp(role, "manager") && !has_perm(path, S_IRUSR)) {
    printf("Permission denied: manager cannot read reports.dat\n"); return 1;
  }
    
  struct stat st;
  if (stat(path, &st) == 0) {
    char ps[10], tb[64];
    permbits(st.st_mode, ps);
    strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M:%S", localtime(&st.st_mtime));
    printf("\n[reports.dat] %s | %lld bytes | %s\n", ps, (long long)st.st_size, tb);
  }
  
  verify_symlink(zone);
  
  int fd = open(path, O_RDONLY);
  if (fd == -1) { perror("open"); return 1; }
  
  Report r;
  printf("\n--- REPORTS ---\n");
  while (read(fd, &r, sizeof(Report)) == sizeof(Report))
    printf("ID:%d | %s | severity:%d | inspector:%s\n", r.id, r.category, r.severity, r.inspector);
  
  close(fd);
  write_log(zone, role, user, "list");
  return 0;
}

// 3.ADD_REPORT
int do_add_report(const char *zone, const char *role, const char *user) {
  char path[150];
  snprintf(path, sizeof(path), "%s/reports.dat", zone);
  
  if (!user) { printf("Missing --user\n"); return 1; }

  if (!district_exists(zone)) return 1;
  
  if (!strcmp(role, "inspector") && !has_perm(path, S_IWGRP)) {
    printf("Permission denied: inspector cannot write\n"); return 1;
  }
  if (!strcmp(role, "manager") && !has_perm(path, S_IWUSR)) {
    printf("Permission denied: manager cannot write\n"); return 1;
  }
  
  // Gasim ultimul id 
  int last_id = 0;
  int fd = open(path, O_RDONLY);
  if (fd != -1) {
    Report tmp;
    while (read(fd, &tmp, sizeof(Report)) == sizeof(Report))
      last_id = tmp.id;
    close(fd);
  }
  
  Report r;
  memset(&r, 0, sizeof(Report));
  r.id = last_id + 1;
  r.timestamp = time(NULL);
  strncpy(r.inspector, user, sizeof(r.inspector) - 1);
  
  printf("Latitude: ");    scanf("%f",   &r.lat);
  printf("Longitude: ");   scanf("%f",   &r.lon);
  printf("Category: ");    scanf("%19s",  r.category);
  printf("Severity: ");    scanf("%d",   &r.severity);
  getchar();
  printf("Description: "); fgets(r.description, sizeof(r.description), stdin);
  
  fd = open(path, O_WRONLY | O_APPEND);
  if (fd == -1) { perror("open"); return 1; }
  write(fd, &r, sizeof(Report));
  close(fd);
  
  make_symlink(zone);
  write_log(zone, role, user, "add_report");
  notify_monitor(zone, role, user);
  printf("Report %d added.\n", r.id);
  return 0;
}

// 4.VIEW
int do_view(const char *zone, const char *role, const char *user, int target_id) {
  char path[150];
  snprintf(path, sizeof(path), "%s/reports.dat", zone);
    
  if (target_id == -1) { printf("Missing id\n"); return 1; }

  if (!district_exists(zone)) return 1;
  
  if (!strcmp(role, "inspector") && !has_perm(path, S_IRGRP)) {
        printf("Permission denied\n"); return 1;
  }
  if (!strcmp(role, "manager") && !has_perm(path, S_IRUSR)) {
      printf("Permission denied\n"); return 1;
    }
  
  int fd = open(path, O_RDONLY);
  if (fd == -1) { perror("open"); return 1; }
  
  Report r;
  int found = 0;
  while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
    if (r.id == target_id) {
      char tb[64];
      strftime(tb, sizeof(tb), "%Y-%m-%d %H:%M:%S", localtime(&r.timestamp));
      printf("ID:          %d\n",         r.id);
      printf("Inspector:   %s\n",         r.inspector);
      printf("GPS:         %.4f, %.4f\n", r.lat, r.lon);
      printf("Category:    %s\n",         r.category);
      printf("Severity:    %d\n",         r.severity);
      printf("Timestamp:   %s\n",         tb);
      printf("Description: %s\n",         r.description);
      found = 1; break;
    }
  }
  if (!found) printf("Not found\n");
  close(fd);
  write_log(zone, role, user, "view");
  return 0;
}

// 5.REMOVE_REPORT
/*
 * do_remove – sterge raportul cu ID-ul dat.
 *
 * Layout fisier (ex: 5 rapoarte, fiecare sizeof(Report) bytes):
 *   [0][1][2][3][4]
 * Daca stergem raportul de la pozitia 1:
 *   - copiem [2] la pozitia [1], [3] la [2], [4] la [3]  (lseek + read/write)
 *   - ftruncate scurteaza cu un record
 *   -> rezultat: [0][2][3][4]
 */
int do_remove(const char *zone, const char *role, const char *user, int target_id) {
  char path[150];
  snprintf(path, sizeof(path), "%s/reports.dat", zone);
  
  if (strcmp(role, "manager") != 0) { printf("Permission denied\n"); return 1; }
  if (!has_perm(path, S_IWUSR)) { printf("Permission denied\n"); return 1; }
  if (target_id == -1) { printf("Missing id\n"); return 1; }

  if (!district_exists(zone)) return 1;
  
  int fd = open(path, O_RDWR);
  if (fd == -1) { perror("open"); return 1; }
  
  // Gasim offset-ul raportului de sters
  Report r;
  off_t del_off = -1, cur = 0;
  while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
    if (r.id == target_id) { del_off = cur; break; }
    cur += sizeof(Report);
  }
  
  if (del_off == -1) { printf("Not found\n"); close(fd); return 1; }
  
  // Shiftam recordurile urmatoare cu o pozitie la stanga 
  off_t rd_pos = del_off + sizeof(Report);
  off_t wr_pos = del_off;
  while (1) {
    lseek(fd, rd_pos, SEEK_SET);
    if (read(fd, &r, sizeof(Report)) != (ssize_t)sizeof(Report)) break;
    lseek(fd, wr_pos, SEEK_SET);
    write(fd, &r, sizeof(Report));
    rd_pos += sizeof(Report);
    wr_pos += sizeof(Report);
  }
  
  // Trunchiem fisierul
  struct stat st;
  fstat(fd, &st);
  ftruncate(fd, st.st_size - sizeof(Report));
  
  close(fd);
  write_log(zone, role, user, "remove_report");
  printf("Removed report %d.\n", target_id);
  return 0;
}

// 6.UPDATE_THRESHOLD: Actualizeaza pragul de severitate din district.cfg. Doar managerul poate face asta. Verifica ca permisiunile sunt exact 640
int do_threshold(const char *zone, const char *role, const char *user, int tval) {
  if (strcmp(role, "manager") != 0) { printf("Permission denied\n"); return 1; }
  if (tval == -1) { printf("Missing threshold\n"); return 1; }

  if (tval < 1 || tval > 5) {
    printf("Invalid threshold (must be 1-5)\n");
    return 1;
}

  if (!district_exists(zone)) return 1;
  
  char path[150];
  snprintf(path, sizeof(path), "%s/district.cfg", zone);
  
  struct stat st;
  if (stat(path, &st) == -1) { perror("stat"); return 1; }
  
  if ((st.st_mode & 0777) != 0640) {
    char ps[10]; permbits(st.st_mode, ps);
    printf("ERROR: district.cfg perms are %s, expected rw-r-----\n", ps);
    return 1;
  }

   if (!has_perm(path, S_IWUSR)) {
     printf("Permission denied: cannot write to district.cfg\n"); return 1;
   }
  
  int fd = open(path, O_WRONLY | O_TRUNC);
  if (fd == -1) { perror("open"); return 1; }
  char buf[32];
  snprintf(buf, sizeof(buf), "%d\n", tval);
  write(fd, buf, strlen(buf));
  close(fd);

  write_log(zone, role, user, "update_threshold");
  printf("Threshold -> %d\n", tval);
  return 0;
}

// 7.FILTER: Filtreaza rapoartele dupa una sau mai multe conditii de forma field:operator:value. Conditiile sunt combinate cu AND implicit
int do_filter(const char *zone, const char *role, const char *user, char **conds, int nconds) {
  char path[150];
   snprintf(path, sizeof(path), "%s/reports.dat", zone);

  if (!district_exists(zone)) return 1;
  
  if (!strcmp(role, "inspector") && !has_perm(path, S_IRGRP)) {
    printf("Permission denied\n"); return 1;
  }
  if (!strcmp(role, "manager") && !has_perm(path, S_IRUSR)) {
    printf("Permission denied\n"); return 1;
  }
  
  int fd = open(path, O_RDONLY);
  if (fd == -1) { perror("open"); return 1; }
  
  Report r;
  printf("\n--- FILTERED REPORTS ---\n");
  while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
    int ok = 1;
    for (int i = 0; i < nconds && ok; i++) {
      char field[50], op[10], value[100];
      if (!parse_condition(conds[i], field, op, value)) { ok = 0; break; }
      ok = match_condition(&r, field, op, value);
    }
    if (ok)
      printf("ID:%d | %s | severity:%d | inspector:%s\n", r.id, r.category, r.severity, r.inspector);
  }
  
  close(fd);
  write_log(zone, role, user, "filter");
  return 0;
}

// 8.REMOVE DISTRICT
int do_remove_district(const char *zone, const char *role, const char *user) {
    if (strcmp(role, "manager") != 0) {
        printf("Permission denied: only manager can remove a district\n");
        return 1;
    }
 
    if (!district_exists(zone)) return 1;
 
    printf("Removing district directory: %s\n", zone);
 
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); return 1; }
 
    if (pid == 0) {
        execl("/bin/rm", "rm", "-rf", zone, (char *)NULL);
        perror("execl");
        exit(1);
    }
 
    // Procesul parinte asteapta copilul
    int status;
    waitpid(pid, &status, 0);
 
    if (WIFEXITED(status) == 0 || WEXITSTATUS(status) != 0) {
        printf("rm -rf failed for district '%s'\n", zone);
        return 1;
    }
 
    printf("District directory '%s' removed.\n", zone);
 
    // Sterge symlink-ul
    char lnk[150];
    snprintf(lnk, sizeof(lnk), "active_reports-%s", zone);
 
    if (unlink(lnk) == -1) {
        if (errno != ENOENT) perror("unlink symlink");
    } else {
        printf("Symlink '%s' removed.\n", lnk);
    }
 
    printf("District '%s' fully removed by %s.\n", zone, user ? user : "?");
    return 0;
}

// Main

int main(int argc, char *argv[]) {
  printf("city_manager started\n");
  
  char *role = NULL, *user = NULL;
  char *cmd  = NULL, *zone = NULL;
  int   target_id = -1, tval = -1;
  
  char *conds[8]; int nconds = 0;
  
  // PAS 1: citim argumentele
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--role"))
      role = argv[++i];
    else if (!strcmp(argv[i], "--user")) 
      user = argv[++i];
    else if (!strcmp(argv[i], "--add"))
      cmd = "add";
    else if (!strcmp(argv[i], "--list")) 
      cmd = "list";
    else if (!strcmp(argv[i], "--add_report")) 
      cmd = "add_report";
    else if (!strcmp(argv[i], "--view")) 
      cmd = "view";
    else if (!strcmp(argv[i], "--remove_report")) 
      cmd = "remove_report";
    else if (!strcmp(argv[i], "--update_threshold")) 
      cmd = "update_threshold";
    else if (!strcmp(argv[i], "--filter")) {
      cmd = "filter";
      nconds = 0;
    }
    else if (!strcmp(argv[i], "--remove_district"))
      cmd = "remove_district";
    else if (zone == NULL && argv[i][0] != '-')
      zone = argv[i];
    else if (cmd && !strcmp(cmd, "update_threshold"))
    {
      char *s = argv[i];
      if (s[0] == '\0') {
            printf("Invalid threshold format\n");
            return 1;
        }
      for (int j = 0; s[j] != '\0'; j++)
     {
        if (s[j] < '0' || s[j] > '9')
        {
            printf("Invalid threshold format\n");
            return 1;
        }
     }

    tval = atoi(s);
    }
    else if (cmd && (!strcmp(cmd, "view") || !strcmp(cmd, "remove_report")))
      target_id = atoi(argv[i]);
    else if (cmd && !strcmp(cmd, "filter") && strchr(argv[i], ':') != NULL) {
        if (nconds < 8)
        conds[nconds++] = argv[i];
    }
  }
  
  
  // PAS 2: verificare argumente
  printf("ROLE=%s USER=%s CMD=%s ZONE=%s\n", role ? role : "null", user ? user : "null", cmd ? cmd : "null", zone ? zone : "null");
  
  if (!cmd || !zone || !role) { printf("Missing arguments\n"); return 1; }
  
  if      (!strcmp(cmd, "add"))              return do_add(zone, role, user);
  else if (!strcmp(cmd, "list"))             return do_list(zone, role, user);
  else if (!strcmp(cmd, "add_report"))       return do_add_report(zone, role, user);
  else if (!strcmp(cmd, "view"))             return do_view(zone, role, user, target_id);
  else if (!strcmp(cmd, "remove_report"))    return do_remove(zone, role, user, target_id);
  else if (!strcmp(cmd, "update_threshold")) return do_threshold(zone, role, user, tval);
  else if (!strcmp(cmd, "filter"))           return do_filter(zone, role, user, conds, nconds);
  else if (!strcmp(cmd, "remove_district"))  return do_remove_district(zone, role, user);
  
  printf("Unknown command\n");
  return 1;
}
