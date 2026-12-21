# City Management System

## Description

A command-line city management application developed in C as part of a university Operating Systems project.

The application manages districts and inspection reports, allowing managers and inspectors to perform different operations based on their roles and file permissions.

The project uses Linux/POSIX system calls to implement process management, inter-process communication, signal handling and file operations.

## Technologies

- C
- Linux / POSIX
- Process management (`fork`, `exec`, `waitpid`)
- Inter-process communication (pipes)
- Signal handling (`SIGINT`, `SIGUSR1`)
- File management and system calls
- File permissions and symbolic links

## Features

### District Management
- Create and remove districts.
- Create district directories and initialize their files.
- Manage district-specific configuration and activity logs.
- Create and verify symbolic links to report files.

### Report Management
- Add, view, list and remove inspection reports.
- Store reports in binary files.
- Filter reports by severity, timestamp, category and inspector.
- Update district severity thresholds.

### Access Control
- Support for manager and inspector roles.
- Permission checks based on Linux file permissions.
- Different access rights for reading, writing and deleting reports.

### Process Management and Monitoring
- Run a separate monitoring process.
- Handle `SIGUSR1` notifications when new reports are added.
- Handle `SIGINT` for monitor shutdown.
- Use pipes for communication between processes.

### Inspector Scoring
- Calculate inspector scores based on report severity.
- Aggregate scores for each inspector within a district.
- Execute the scoring program as a separate process.

## Project Structure

The project consists of four main executable components:

- `city_manager` – handles district and report management.
- `city_hub` – provides an interactive command interface and coordinates monitoring and scoring operations.
- `monitor_reports` – handles signals and monitors report-related events.
- `scorer` – calculates inspector scores.

## Compilation

Compile the source files using GCC:

```bash
gcc city_manager.c -o city_manager
gcc city_hub.c -o city_hub
gcc monitor_reports.c -o monitor_reports
gcc scorer.c -o scorer
```

## Usage

Examples of supported commands:

```bash
# Create a district
./city_manager --role manager --user teo --add timisoara

# List reports
./city_manager --role manager --user teo --list timisoara

# Add a report
./city_manager --role inspector --user teo --add_report timisoara

# View a specific report
./city_manager --role manager --user teo --view timisoara 1

# Filter reports
./city_manager --role manager --user teo --filter timisoara severity:>=3

# Update district threshold
./city_manager --role manager --user teo --update_threshold timisoara 4

# Start the interactive hub
./city_hub
```

## Academic Context

Developed as a university project to practice Linux system programming, process synchronization, inter-process communication and file management.
