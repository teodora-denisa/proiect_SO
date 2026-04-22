#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <stdlib.h>
#include <sys/types.h>
#include <dirent.h>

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

/* 
   HELPER: converteste biti de permisiune in
   string simbolic (ex: rw-rw-r--)
   */
void mode_to_string(mode_t mode, char *out) {
    out[0] = (mode & S_IRUSR) ? 'r' : '-';
    out[1] = (mode & S_IWUSR) ? 'w' : '-';
    out[2] = (mode & S_IXUSR) ? 'x' : '-';
    out[3] = (mode & S_IRGRP) ? 'r' : '-';
    out[4] = (mode & S_IWGRP) ? 'w' : '-';
    out[5] = (mode & S_IXGRP) ? 'x' : '-';
    out[6] = (mode & S_IROTH) ? 'r' : '-';
    out[7] = (mode & S_IWOTH) ? 'w' : '-';
    out[8] = (mode & S_IXOTH) ? 'x' : '-';
    out[9] = '\0';
}

/* 
   HELPER: verifica permisiunile unui fisier
   cu stat() si compara cu masca ceruta.
   Returneaza 1 daca are access, 0 altfel.
*/
int check_permission(const char *path, mode_t required_bits) {
    struct stat st;
    if (stat(path, &st) == -1) {
        perror("stat");
        return 0;
    }
    return (st.st_mode & required_bits) == required_bits;
}

/* 
   HELPER: scrie o linie in logged_district
   cu timestamp, rol si utilizator.
*/
void log_action(const char *district, const char *role,
                const char *user, const char *action) {
    char log_path[150];
    sprintf(log_path, "%s/logged_district", district);

    /* Inainte de scriere, verificam ca fisierul
       permite scriere owner (manager).
       Inspectorul nu are voie sa scrie (644 = rw-r--r--,
       doar owner poate scrie). Simulam: managerul e owner,
       inspectorul e "other" -> other nu are 'w'. */
    struct stat st;
    if (stat(log_path, &st) == 0) {
        if (strcmp(role, "inspector") == 0) {
            /* other write bit trebuie sa lipseasca */
            if (st.st_mode & S_IWOTH) {
                printf("WARNING: logged_district has unexpected write permission for others\n");
            }
            /* inspectorul nu poate scrie in log */
            printf("Note: inspector cannot write to log (permission 644 - owner only)\n");
            return;
        }
    }

    int fd = open(log_path, O_WRONLY | O_APPEND);
    if (fd == -1) {
        perror("open log");
        return;
    }

    time_t now = time(NULL);
    char timebuf[64];
    struct tm *tm_info = localtime(&now);
    strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tm_info);

    char line[300];
    snprintf(line, sizeof(line), "[%s] role=%s user=%s action=%s\n",
             timebuf, role ? role : "?", user ? user : "?", action);

    write(fd, line, strlen(line));
    close(fd);
}

/* 
   AI-ASSISTED FUNCTION 1: parse_condition
   Imparte un string "field:operator:value"
   in cele 3 componente ale sale.
   Returneaza 1 la succes, 0 la eroare.
*/
int parse_condition(const char *input, char *field, char *op, char *value) {
    /* Copiem input-ul pentru a-l putea modifica */
    char buf[256];
    strncpy(buf, input, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    /* Primul token: field (pana la primul ':') */
    char *token = strtok(buf, ":");
    if (!token) return 0;
    strncpy(field, token, 49);
    field[49] = '\0';

    /* Al doilea token: operator */
    token = strtok(NULL, ":");
    if (!token) return 0;
    strncpy(op, token, 9);
    op[9] = '\0';

    /* Al treilea token: value (restul stringului) */
    token = strtok(NULL, "");
    if (!token) return 0;
    strncpy(value, token, 99);
    value[99] = '\0';

    return 1;
}

/* 
   AI-ASSISTED FUNCTION 2: match_condition
   Verifica daca un raport satisface conditia
   descrisa prin (field, op, value).
   Returneaza 1 daca satisface, 0 altfel.
*/
int match_condition(Report *r, const char *field,
                    const char *op, const char *value) {

    /* Campuri numerice: severity */
    if (strcmp(field, "severity") == 0) {
        int val = atoi(value);
        int s   = r->severity;
        if (strcmp(op, "==") == 0) return s == val;
        if (strcmp(op, "!=") == 0) return s != val;
        if (strcmp(op, "<")  == 0) return s <  val;
        if (strcmp(op, "<=") == 0) return s <= val;
        if (strcmp(op, ">")  == 0) return s >  val;
        if (strcmp(op, ">=") == 0) return s >= val;
    }

    /* Campuri numerice: timestamp */
    if (strcmp(field, "timestamp") == 0) {
        time_t val = (time_t)atol(value);
        time_t t   = r->timestamp;
        if (strcmp(op, "==") == 0) return t == val;
        if (strcmp(op, "!=") == 0) return t != val;
        if (strcmp(op, "<")  == 0) return t <  val;
        if (strcmp(op, "<=") == 0) return t <= val;
        if (strcmp(op, ">")  == 0) return t >  val;
        if (strcmp(op, ">=") == 0) return t >= val;
    }

    /* Campuri string: category */
    if (strcmp(field, "category") == 0) {
        int cmp = strcmp(r->category, value);
        if (strcmp(op, "==") == 0) return cmp == 0;
        if (strcmp(op, "!=") == 0) return cmp != 0;
        if (strcmp(op, "<")  == 0) return cmp <  0;
        if (strcmp(op, "<=") == 0) return cmp <= 0;
        if (strcmp(op, ">")  == 0) return cmp >  0;
        if (strcmp(op, ">=") == 0) return cmp >= 0;
    }

    /* Campuri string: inspector */
    if (strcmp(field, "inspector") == 0) {
        int cmp = strcmp(r->inspector, value);
        if (strcmp(op, "==") == 0) return cmp == 0;
        if (strcmp(op, "!=") == 0) return cmp != 0;
        if (strcmp(op, "<")  == 0) return cmp <  0;
        if (strcmp(op, "<=") == 0) return cmp <= 0;
        if (strcmp(op, ">")  == 0) return cmp >  0;
        if (strcmp(op, ">=") == 0) return cmp >= 0;
    }

    return 0;
}

/* 
   HELPER: creeaza sau actualizeaza symlink-ul
   active_reports-<district> -> reports.dat
 */
void create_symlink(const char *district) {
    char link_name[150];
    char target[150];

    sprintf(link_name, "active_reports-%s", district);
    sprintf(target, "%s/reports.dat", district);

    /* Stergem symlink-ul vechi daca exista */
    struct stat lst;
    if (lstat(link_name, &lst) == 0) {
        unlink(link_name);
    }

    if (symlink(target, link_name) == -1) {
        perror("symlink");
    } else {
        printf("Symlink created: %s -> %s\n", link_name, target);
    }
}

/* 
   HELPER: verifica daca un symlink e dangling
*/
void check_symlink(const char *district) {
    char link_name[150];
    sprintf(link_name, "active_reports-%s", district);

    struct stat lst;
    /* lstat vede symlink-ul in sine, nu tinta */
    if (lstat(link_name, &lst) == -1) {
        printf("No symlink found for district: %s\n", district);
        return;
    }

    if (S_ISLNK(lst.st_mode)) {
        /* stat urmareste link-ul; daca esueaza = dangling */
        struct stat st;
        if (stat(link_name, &st) == -1) {
            printf("WARNING: dangling symlink detected: %s\n", link_name);
        }
    }
}

/* 
   PASUL 3: ADD
   Creeaza directorul districtului si fisierele
   sale cu permisiunile corecte.
*/
int cmd_add(const char *district, const char *role, const char *user) {

    mkdir(district, 0750);

    char path1[150], path2[150], path3[150];
    sprintf(path1, "%s/reports.dat",     district);
    sprintf(path2, "%s/district.cfg",    district);
    sprintf(path3, "%s/logged_district", district);

    int fd1 = open(path1, O_CREAT | O_WRONLY, 0664);
    close(fd1);

    int fd2 = open(path2, O_CREAT | O_WRONLY, 0640);
    write(fd2, "2\n", 2);   /* prag implicit de severitate = 2 */
    close(fd2);

    int fd3 = open(path3, O_CREAT | O_WRONLY, 0644);
    close(fd3);

    /* Setam explicit permisiunile cu chmod() */
    chmod(district, 0750);
    chmod(path1,    0664);
    chmod(path2,    0640);
    chmod(path3,    0644);

    /* Cream symlink-ul pentru district */
    create_symlink(district);

    log_action(district, role, user, "add_district");
    printf("District '%s' created.\n", district);
    return 0;
}

/* 
   PASUL 4: LIST
   Listeaza toate rapoartele dintr-un district,
   afisand si metadatele fisierului (permisiuni,
   dimensiune, data modificarii).
*/
int cmd_list(const char *district, const char *role, const char *user,
             const char *filter_type, int filter_value) {

    char path[150];
    sprintf(path, "%s/reports.dat", district);

    /* Verificare rol */
    if (strcmp(role, "inspector") != 0 && strcmp(role, "manager") != 0) {
        printf("Permission denied\n");
        return 1;
    }

    /* Verificare permisiune cu stat() pe reports.dat
       Inspectorul e in grup -> are nevoie de S_IRGRP
       Managerul e owner     -> are nevoie de S_IRUSR  */
    if (strcmp(role, "inspector") == 0) {
        if (!check_permission(path, S_IRGRP)) {
            printf("Permission denied: inspector cannot read reports.dat\n");
            return 1;
        }
    } else {
        if (!check_permission(path, S_IRUSR)) {
            printf("Permission denied: manager cannot read reports.dat\n");
            return 1;
        }
    }

    /* Afisam metadatele fisierului */
    struct stat st;
    if (stat(path, &st) == 0) {
        char perm_str[10];
        mode_to_string(st.st_mode, perm_str);

        char timebuf[64];
        struct tm *tm_info = localtime(&st.st_mtime);
        strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tm_info);

        printf("\n[reports.dat] permissions: %s | size: %lld bytes | last modified: %s\n",
               perm_str, (long long)st.st_size, timebuf);
    }

    /* Verificam symlink-ul (dangling link detection) */
    check_symlink(district);

    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    Report r;
    printf("\n--- REPORTS ---\n");

    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {

        /* Filtru simplu */
        if (filter_type) {
            if (strcmp(filter_type, "severity") == 0
                && r.severity != filter_value)
                continue;
        }

        printf("ID:%d | %s | severity:%d | inspector:%s\n",
               r.id, r.category, r.severity, r.inspector);
    }

    close(fd);
    log_action(district, role, user, "list");
    return 0;
}

/* 
   PASUL 5: ADD_REPORT
   Adauga un raport nou in fisierul binar.
   ID-ul este auto-incrementat.
 */
int cmd_add_report(const char *district, const char *role, const char *user) {

    char path[150];
    sprintf(path, "%s/reports.dat", district);

    if (user == NULL) {
        printf("Missing user\n");
        return 1;
    }

    /* Verificare permisiune scriere:
       inspector -> grup  -> S_IWGRP
       manager   -> owner -> S_IWUSR */
    if (strcmp(role, "inspector") == 0) {
        if (!check_permission(path, S_IWGRP)) {
            printf("Permission denied: inspector cannot write to reports.dat\n");
            return 1;
        }
    } else {
        if (!check_permission(path, S_IWUSR)) {
            printf("Permission denied: manager cannot write to reports.dat\n");
            return 1;
        }
    }

    int fd_read = open(path, O_RDONLY);

    int last_id = 0;
    Report tmp;

    if (fd_read != -1) {
        while (read(fd_read, &tmp, sizeof(Report)) == sizeof(Report))
            last_id = tmp.id;
        close(fd_read);
    }

    Report r;
    r.id = last_id + 1;
    strcpy(r.inspector, user);

    printf("Latitude: ");
    scanf("%f", &r.lat);

    printf("Longitude: ");
    scanf("%f", &r.lon);

    printf("Category: ");
    scanf("%19s", r.category);

    printf("Severity: ");
    scanf("%d", &r.severity);

    getchar(); // consumă newline rămas

    printf("Description: ");
    fgets(r.description, sizeof(r.description), stdin);

    int fd_write = open(path, O_WRONLY | O_APPEND);
    if (fd_write == -1) {
        perror("open");
        return 1;
    }

    write(fd_write, &r, sizeof(Report));
    close(fd_write);

    /* Actualizam symlink-ul dupa adaugare */
    create_symlink(district);

    log_action(district, role, user, "add_report");
    printf("Report %d added by %s.\n", r.id, user);
    return 0;
}

/* 
   PASUL 6: VIEW
   Afiseaza detaliile complete ale unui raport
   identificat prin ID.
 */
int cmd_view(const char *district, const char *role,
             const char *user, int target_id) {

    char path[150];
    sprintf(path, "%s/reports.dat", district);

    if (target_id == -1) {
        printf("Missing id\n");
        return 1;
    }

    /* Ambele roluri pot citi: verificam bitul corespunzator */
    if (strcmp(role, "inspector") == 0) {
        if (!check_permission(path, S_IRGRP)) {
            printf("Permission denied\n");
            return 1;
        }
    } else {
        if (!check_permission(path, S_IRUSR)) {
            printf("Permission denied\n");
            return 1;
        }
    }

    int fd = open(path, O_RDONLY);
    if (fd == -1) return 1;

    Report r;
    int found = 0;

    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
        if (r.id == target_id) {
            char timebuf[64];
            struct tm *tm_info = localtime(&r.timestamp);
            strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tm_info);

            printf("ID:          %d\n",         r.id);
            printf("Inspector:   %s\n",         r.inspector);
            printf("GPS:         %.4f, %.4f\n", r.lat, r.lon);
            printf("Category:    %s\n",         r.category);
            printf("Severity:    %d\n",         r.severity);
            printf("Timestamp:   %s\n",         timebuf);
            printf("Description: %s\n",         r.description);
            found = 1;
            break;
        }
    }

    if (!found) printf("Not found\n");

    close(fd);
    log_action(district, role, user, "view");
    return 0;
}

/* 
   PASUL 7: REMOVE_REPORT (cu lseek + ftruncate)
   Sterge un raport shiftand toate recordurile
   urmatoare cu o pozitie, apoi trunchiaza.
*/
int cmd_remove_report(const char *district, const char *role,
                      const char *user, int target_id) {

    char path[150];
    sprintf(path, "%s/reports.dat", district);

    /* Verificare rol */
    if (strcmp(role, "manager") != 0) {
        printf("Permission denied\n");
        return 1;
    }

    /* Verificare permisiune cu stat() */
    if (!check_permission(path, S_IWUSR)) {
        printf("Permission denied: cannot write to reports.dat\n");
        return 1;
    }

    if (target_id == -1) {
        printf("Missing report id\n");
        return 1;
    }

    /* Deschidem fisierul read+write */
    int fd = open(path, O_RDWR);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    /* Citim toate rapoartele si gasim pozitia celui de sters */
    Report r;
    off_t  delete_offset = -1;
    int    found         = 0;
    off_t  current       = 0;

    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
        if (r.id == target_id) {
            delete_offset = current;
            found = 1;
            break;
        }
        current += sizeof(Report);
    }

    if (!found) {
        printf("Not found\n");
        close(fd);
        return 1;
    }

    /* Mutam toate rapoartele de dupa cel sters cu o pozitie mai devreme,
       folosind lseek() */
    off_t read_offset  = delete_offset + sizeof(Report);
    off_t write_offset = delete_offset;

    while (1) {
        /* Mutam capul de citire la urmatorul record */
        if (lseek(fd, read_offset, SEEK_SET) == -1) break;

        ssize_t n = read(fd, &r, sizeof(Report));
        if (n != (ssize_t)sizeof(Report)) break;

        /* Mutam capul de scriere la pozitia anterioara */
        if (lseek(fd, write_offset, SEEK_SET) == -1) break;
        write(fd, &r, sizeof(Report));

        read_offset  += sizeof(Report);
        write_offset += sizeof(Report);
    }

    /* Obtinem dimensiunea actuala, o reducem cu un record */
    struct stat st;
    fstat(fd, &st);
    off_t new_size = st.st_size - sizeof(Report);

    /* Trunchiem fisierul cu ftruncate() */
    if (ftruncate(fd, new_size) == -1) {
        perror("ftruncate");
        close(fd);
        return 1;
    }

    close(fd);
    log_action(district, role, user, "remove_report");
    printf("Removed report %d.\n", target_id);
    return 0;
}

/* 
   PASUL 8: UPDATE_THRESHOLD
   Actualizeaza pragul de severitate din
   district.cfg. Doar managerul poate face asta.
   Verifica ca permisiunile sunt exact 640.
 */
int cmd_update_threshold(const char *district, const char *role,
                         const char *user, int threshold_value) {

    /* Doar managerul poate modifica district.cfg */
    if (strcmp(role, "manager") != 0) {
        printf("Permission denied\n");
        return 1;
    }

    char cfg_path[150];
    sprintf(cfg_path, "%s/district.cfg", district);

    /* Verificam cu stat() ca permisiunile sunt exact 640.
       Daca cineva le-a schimbat, refuzam si afisam diagnostic. */
    struct stat st;
    if (stat(cfg_path, &st) == -1) {
        perror("stat district.cfg");
        return 1;
    }

    /* Extragem doar cei 9 biti de permisiune */
    mode_t perms = st.st_mode & 0777;
    if (perms != 0640) {
        char perm_str[10];
        mode_to_string(st.st_mode, perm_str);
        printf("ERROR: district.cfg has unexpected permissions: %s (expected rw-r-----)\n",
               perm_str);
        printf("Refusing to write. Please restore permissions to 640.\n");
        return 1;
    }

    if (threshold_value == -1) {
        printf("Missing threshold value\n");
        return 1;
    }

    /* Scriem noul prag, trunchind fisierul */
    int fd = open(cfg_path, O_WRONLY | O_TRUNC);
    if (fd == -1) {
        perror("open district.cfg");
        return 1;
    }

    char buf[32];
    snprintf(buf, sizeof(buf), "%d\n", threshold_value);
    write(fd, buf, strlen(buf));
    close(fd);

    log_action(district, role, user, "update_threshold");
    printf("Threshold updated to %d.\n", threshold_value);
    return 0;
}

/* 
   PASUL 9: FILTER
   Filtreaza rapoartele dupa una sau mai multe
   conditii de forma field:operator:value.
   Conditiile sunt combinate cu AND implicit.
*/
int cmd_filter(const char *district, const char *role, const char *user,
               char **filter_conditions, int filter_count,
               const char *filter_type, int filter_value) {

    char path[150];
    sprintf(path, "%s/reports.dat", district);

    /* Ambele roluri pot folosi filter, ca si list */
    if (strcmp(role, "inspector") == 0) {
        if (!check_permission(path, S_IRGRP)) {
            printf("Permission denied\n");
            return 1;
        }
    } else {
        if (!check_permission(path, S_IRUSR)) {
            printf("Permission denied\n");
            return 1;
        }
    }

    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    Report r;
    printf("\n--- FILTERED REPORTS ---\n");

    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {

        int match = 1;

        /* Iterare prin toate conditiile (AND implicit) */
        for (int c = 0; c < filter_count && match; c++) {
            char field[50], op[10], value[100];

            if (!parse_condition(filter_conditions[c], field, op, value)) {
                printf("Invalid condition: %s\n", filter_conditions[c]);
                match = 0;
                break;
            }

            if (!match_condition(&r, field, op, value)) {
                match = 0;
            }
        }

        /* Filtru simplu vechi (compatibilitate) */
        if (filter_type) {
            if (strcmp(filter_type, "severity") == 0
                && r.severity != filter_value)
                match = 0;
        }

        if (match) {
            printf("ID:%d | %s | severity:%d | inspector:%s\n",
                   r.id, r.category, r.severity, r.inspector);
        }
    }

    close(fd);
    log_action(district, role, user, "filter");
    return 0;
}

/* 
   MAIN
*/
int main(int argc, char *argv[]) {

    printf("city_manager started\n");

    char *role     = NULL;
    char *user     = NULL;
    char *command  = NULL;
    char *district = NULL;

    int   target_id    = -1;
    int   filter_value = -1;        /* pastrat pentru compatibilitate */
    char *filter_type  = NULL;      /* pastrat pentru compatibilitate */

    /* Conditii multiple pentru filter (max 8) */
    char *filter_conditions[8];
    int   filter_count = 0;

    /* Valoare pentru update_threshold */
    int threshold_value = -1;

    /* PASUL 1: citim argumentele  */
    for (int i = 1; i < argc; i++) {

        if (strcmp(argv[i], "--role") == 0)
            role = argv[++i];

        else if (strcmp(argv[i], "--user") == 0)
            user = argv[++i];

        else if (strcmp(argv[i], "--add") == 0)
            command = "add";

        else if (strcmp(argv[i], "--list") == 0)
            command = "list";

        else if (strcmp(argv[i], "--add_report") == 0)
            command = "add_report";

        else if (strcmp(argv[i], "--view") == 0)
            command = "view";

        else if (strcmp(argv[i], "--remove_report") == 0)
            command = "remove_report";

        else if (strcmp(argv[i], "--update_threshold") == 0)
            command = "update_threshold";

        else if (strcmp(argv[i], "--filter") == 0) {
            command = "filter";
            
            if (i + 2 < argc && strchr(argv[i+1], ':') == NULL) {
                filter_type  = argv[++i];
                filter_value = atoi(argv[++i]);
            }
        }

        else if (argv[i][0] == '-')
            continue;

        else if (district == NULL)
            district = argv[i];

        else if (strcmp(command ? command : "", "filter") == 0
                 && strchr(argv[i], ':') != NULL
                 && filter_count < 8) {
            /* Conditie de forma field:op:value */
            filter_conditions[filter_count++] = argv[i];
        }

        else if (strcmp(command ? command : "", "update_threshold") == 0
                 && threshold_value == -1) {
            threshold_value = atoi(argv[i]);
        }

        else {
            target_id = atoi(argv[i]);
        }
    }

    /* PASUL 2: verificare argumente */
    printf("ROLE=%s\nUSER=%s\nCOMMAND=%s\nDISTRICT=%s\n",
           role     ? role     : "(null)",
           user     ? user     : "(null)",
           command  ? command  : "(null)",
           district ? district : "(null)");

    if (!command || !district) {
        printf("Missing arguments\n");
        return 1;
    }

    /* PASUL 3: ADD  */
    if (strcmp(command, "add") == 0)
        return cmd_add(district, role, user);

    /*  PASUL 4: LIST  */
    else if (strcmp(command, "list") == 0)
        return cmd_list(district, role, user, filter_type, filter_value);

    /* PASUL 5: ADD_REPORT */
    else if (strcmp(command, "add_report") == 0)
        return cmd_add_report(district, role, user);

    /*  PASUL 6: VIEW */
    else if (strcmp(command, "view") == 0)
        return cmd_view(district, role, user, target_id);

    /* PASUL 7: REMOVE_REPORT (cu lseek + ftruncate)  */
    else if (strcmp(command, "remove_report") == 0)
        return cmd_remove_report(district, role, user, target_id);

    /*  PASUL 8: UPDATE_THRESHOLD  */
    else if (strcmp(command, "update_threshold") == 0)
        return cmd_update_threshold(district, role, user, threshold_value);

    /* PASUL 9: FILTER */
    else if (strcmp(command, "filter") == 0)
        return cmd_filter(district, role, user,
                          filter_conditions, filter_count,
                          filter_type, filter_value);

    return 0;
}
