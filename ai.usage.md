AI Usage Documentation – Phase 1 (varianta student)

Tool folosit: Claude (claude.ai) – asistent AI

Context: Comanda filter interpreteaza conditii de forma
field:operator:value (ex: severity:>=:2) si le compara cu structura
Report.

Am folosit AI doar pentru: - parse_condition - match_condition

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
modificari restul: scris de mine
