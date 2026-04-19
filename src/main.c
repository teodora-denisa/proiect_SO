#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <stdlib.h>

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

int main(int argc, char *argv[]) {

    printf("city_manager started\n");

    char *role = NULL;
    char *user = NULL;
    char *command = NULL;
    char *district = NULL;

    int target_id = -1; 

    // PASUL 1: citim argumentele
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

	 else if (argv[i][0] == '-')
	   continue;

        else if (district == NULL)
            district = argv[i];

        else
            target_id = atoi(argv[i]);
    }

    // PASUL 2: verificare
    printf("ROLE=%s\nUSER=%s\nCOMMAND=%s\nDISTRICT=%s\n",
           role, user, command, district);

    // PASUL 3: ADD
    if (command != NULL && strcmp(command, "add") == 0) {

        mkdir(district, 0750);

        char path1[100], path2[100], path3[100];
        sprintf(path1, "%s/reports.dat", district);
        sprintf(path2, "%s/district.cfg", district);
        sprintf(path3, "%s/logged_district", district);

        int fd1 = open(path1, O_CREAT | O_WRONLY, 0664);
        close(fd1);

        int fd2 = open(path2, O_CREAT | O_WRONLY, 0640);
        write(fd2, "2\n", 2);
        close(fd2);

        int fd3 = open(path3, O_CREAT | O_WRONLY, 0644);
        close(fd3);

        chmod(district, 0750);
        chmod(path1, 0664);
        chmod(path2, 0640);
        chmod(path3, 0644);
    }

    // PASUL 4: list
    else if (command != NULL && strcmp(command, "list") == 0) {

        char path[100];
        sprintf(path, "%s/reports.dat", district);

        int fd = open(path, O_RDONLY);

        if (fd == -1) {
            perror("cannot open reports.dat");
            return 1;
        }

        printf("\n--- REPORTS ---\n");

        Report r;
        while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {
            printf("ID:%d | %s | severity:%d | inspector:%s\n",
                   r.id, r.category, r.severity, r.inspector);
        }

        close(fd);
    }

    // PASUL 5: add_report
    else if (command != NULL && strcmp(command, "add_report") == 0) {

        char path[100];
        sprintf(path, "%s/reports.dat", district);

        int fd_read = open(path, O_RDONLY);

        int last_id = 0;
        Report tmp;

        if (fd_read != -1) {
            while (read(fd_read, &tmp, sizeof(Report)) == sizeof(Report)) {
                last_id = tmp.id;
            }
            close(fd_read);
        }

        Report r;

        r.id = last_id + 1;
        strcpy(r.inspector, user);

        r.lat = 45.75;
        r.lon = 21.23;

        strcpy(r.category, "road");
        r.severity = 2;

        r.timestamp = time(NULL);

        strcpy(r.description, "generated report");

        int fd_write = open(path, O_WRONLY | O_APPEND);

        if (fd_write == -1) {
            perror("open reports.dat");
            return 1;
        }

        write(fd_write, &r, sizeof(Report));
        close(fd_write);
    }

    //PASUL 6: view
    else if (command != NULL && strcmp(command, "view") == 0) {

    char path[100];
    sprintf(path, "%s/reports.dat", district);

    int fd = open(path, O_RDONLY);

    if (fd == -1) {
        perror("cannot open reports.dat");
        return 1;
    }

    Report r;
    int found = 0;

    while (read(fd, &r, sizeof(Report)) == sizeof(Report)) {

        if (r.id == target_id) {

            printf("\n--- REPORT FOUND ---\n");
            printf("ID: %d\n", r.id);
            printf("Inspector: %s\n", r.inspector);
            printf("Category: %s\n", r.category);
            printf("Severity: %d\n", r.severity);
            printf("Lat: %.2f Lon: %.2f\n", r.lat, r.lon);
            printf("Description: %s\n", r.description);
            printf("Timestamp: %ld\n", r.timestamp);

            found = 1;
            break;
        }
    }

    if (!found)
        printf("Report with ID %d not found\n", target_id);

    close(fd);
}
    return 0;
}
