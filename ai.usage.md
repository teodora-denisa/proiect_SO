AI Usage Documentation – Phase 1

Tool folosit: Claude (claude.ai) – asistent AI

Context: Comanda filter interpreteaza conditii de forma
field:operator:value (ex: severity:>=:2) si le compara cu structura
Report.

Am folosit AI pentru: - parse_condition - match_condition

Prompt 1 - parse_condition: Am cerut o functie care sparge stringul in 3
parti. AI a folosit strtok.

Ce am schimbat: - am inlocuit strcpy cu strncpy ca sa evit overflow - am
adaugat terminator ‘ ’ - am facut copie locala pentru strtok

Prompt 2 - match_condition: AI a generat if-uri pentru fiecare camp.

Ce am schimbat: - atoi -> atol pentru timestamp - verificari mai clare
pe string

Ce am invatat: - strtok modifica stringul - AI nu pune siguranta pe
buffer - time_t trebuie tratat cu grija - codul AI trebuie verificat
manual

Rezumat: parse_condition: AI + modificari match_condition: AI +
modificari.

Phase 2 – Procese și semnale

În faza 2 am folosit AI doar ca ajutor de înțelegere pentru partea de procese și comunicare între programe.

Unde am folosit AI:
- folosirea sigaction() în loc de signal()
- trimiterea de semnale între procese cu kill()
- ideea de folosire a fișierului .monitor_pid pentru salvarea PID-ului
- fluxul general: monitor pornire, salvare PID, city_manager citește PID, trimite SIGUSR1

De ce am folosit AI:
Pentru că nu eram complet sigur cum se leagă corect două programe diferite prin semnale și cum trebuie gestionate cazurile de eroare (PID lipsă, kill eșuat etc.).

Ce am păstrat din AI:
- conceptul de comunicare prin semnale (SIGUSR1)
- structura generală a interacțiunii dintre city_manager și monitor_reports
- ideea de verificare a PID-ului din fișier înainte de trimitere

Ce am implementat și adaptat eu:
- integrarea notificării direct în add_report
- citirea PID-ului din .monitor_pid și validarea lui
- tratarea cazurilor de eroare (monitor inexistent / kill eșuat)
- scrierea clară în log în funcție de rezultat (OK / FAILED)
- testarea manuală a tuturor scenariilor
- păstrarea compatibilității cu funcționalitățile din Phase 1

Ce am înțeles:
- procesele în UNIX comunică prin semnale și trebuie PID valid
- sigaction() este mai sigur și mai corect decât signal()
- orice comunicare între procese trebuie tratată cu verificări de eroare
- sincronizarea între programe este esențială pentru comportament corect

Concluzie:
AI a fost folosit doar ca suport pentru înțelegerea conceptelor de procese și semnale. Implementarea finală, integrarea în proiect și testarea au fost făcute de mine, adaptate complet cerințelor din proiect.

Phase 3

În faza 3 am folosit AI mai ales pentru a înțelege mai bine conceptele de pipe-uri și redirecționarea file descriptorilor între procese.

Unde am folosit AI:

- explicații despre cum funcționează pipe()
- diferența dintre dup2() și setenv()/getenv()
- folosirea fdopen() pentru citirea din pipe cu fgets()
- înțelegerea fluxului dintre procese: parent ↔ child
- clarificări despre STDIN / STDOUT și file descriptorii 0, 1, 2

Ce am implementat și adaptat eu:
- integrarea funcționalității de monitorizare în programul city_hub
- crearea comunicării dintre procesele hub_mon si monitor_reports
- folosirea unui pipe() pentru transmiterea mesajelor de la monitor către hub
- utilizarea dup2() pentru redirecționarea outputului programului scorer către pipe
- transmiterea descriptorului de fișier către monitor folosind setenv() și getenv()
- folosirea fdopen() și fgets() pentru citirea mai ușoară a mesajelor din pipe
- afișarea mesajelor monitorului în timp real în terminal
- verificarea existenței unui monitor deja pornit înainte de lansarea altuia
- gestionarea corectă a proceselor copil și a închiderii descriptorilor nefolosiți
- testarea separată a comunicării dintre toate programele implicate
