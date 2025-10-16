Tema 3 - PCOM - Client Web. Comunicatie cu REST API.

Descriere

- Aplicatie in C care comunica cu un server REST.
- Accepta comenzi in linia de comanda (login, get\_access, get\_movie etc.).
- Afiseaza raspunsurile intr-un format prietenos.


Compilarea

- `make` sau `gcc main.c helper.c request.c buffer.c -o client -lparson`
- Ruleaza cu `./client`.


Punctaj
- .venv/bin/python3 checker.py ./client --debug --admin "valentin.ogrezeanu:8a0364f76d3e" 
o rulare clasica ofera local un punctaj de 62 de puncte, blocandu-se la get_collection
Extracted object: {'title': 'Top IMDB', 'owner': 'test_1747925316_6X9ZM4', 'movies': []}
    PASSED: fields match!
FATAL ERROR: Collection movies mismatch: [] != ['The Dark Knight', 'The Lord of the Rings 1-3']!

- .venv/bin/python3 checker.py ./client --debug -i --admin "valentin.ogrezeanu:8a0364f76d3e"
astfel va rula oferind punctajul 86/100 pierderi fiind la add_collection, get_collection
delete_movie_from_collection


Flux de lucru general

- Citeste o comanda de la tastatura.
- Valideaza argumentele (ex. id numeric, token prezent).
- Construieste cererea HTTP (GET/POST/DELETE) linie cu linie (sprintf + 
compute_message).
- Deschide socket (open_connection), trimite (send_to_server), primeste
(receive_from_server).
- Extrage codul HTTP (get_response_code) si corpul JSON.
- Parseaza JSON cu Parson si afiseaza datele.
- Inchide socket-ul la finalul comenzii.
 

Functii cheie folosite in client.c

1. login / login_admin
- se cere username si parola de la stdin.
- se construieste un JSON cu aceste date si se trimite POST la 
/api/v1/tema/auth/login (sau /login-admin pentru admin).
- daca serverul raspunde cu 2xx, se extrage si retine cookie-ul 
de sesiune pentru cererile ulterioare.

2. get_access
- se trimite GET la /api/v1/tema/auth/access cu cookie-ul in header.
- raspunsul contine un JWT in JSON; acesta se parseaza si se pastreaza 
intr-o variabila globala.

3. get_movies
- trimite GET la /api/v1/tema/library/movies cu header Authorization: 
Bearer <token>.
- a succes, parseaza JSON-ul cu cheia movies (array de obiecte {id, title}), 
il afiseaza linie cu linie si populeaza un cache local de ID-uri.

4. get_movie
- solicitare id= de la utilizator, validare numeric.
- GET la /api/v1/tema/library/movies/{id} cu acelasi header.
- la 2xx, parseaza obiectul JSON (title, year, description, rating) si 
afiseaza camp cu camp.

5. add_movie
- prompt pentru title, year, description, rating.
- creeaza JSON cu aceste campuri si trimite POST la 
/api/v1/tema/library/movies.
- la 2xx afiseaza “SUCCESS: Film adaugat”, la 400 “ERROR: Date invalide 
sau incomplete.”, la 401/403 “ERROR: Fara acces library.”.

6. delete_movie

Prompt id=, validare.
- DELETE la /api/v1/tema/library/movies/{id} cu Authorization.
- se trateaza codurile 2xx, 401/403 si 404 in mesaje dedicate.

7. get_collections
- GET la /api/v1/tema/library/collections cu header JWT.
- aspunsul este un JSON array de obiecte {id, title, owner, movies}; 
clientul extrage si afiseaza doar #id: title.

8. get_collection
- prompt id=, validare.
- GET la /api/v1/tema/library/collections/{id}.
- la succes parseaza campurile title, owner si array-ul movies (fiecare cu 
id si title) si afiseaza totul.

9. add_collection
- prompt pentru title si num_movies, apoi cere movie_id[i] pentru fiecare.
- inainte de POST, verifica client-side ca fiecare movie_id exista in cache-ul
populat de get_movies; daca nu, afiseaza ERROR: Date invalide sau incomplete.
și nu trimite cererea.
- la validare, construieste JSON doar cu { "title": ... } si trimite POST la 
/api/v1/tema/library/collections.

10.  add_movie_to_collection
- prompt collection_id= si movie_id=.
- construieste JSON cu { "id": movie_id } si trimite POST la 
/api/v1/tema/library/collections/{collection_id}/movies.
- afiseaza “SUCCESS: Film adaugat in colectie” sau mesajele de 
eroare 400/401/403/404.

11.  delete_movie_from_collection
- prompt pentru aceleasi doua ID-uri, apoi trimite DELETE la 
/api/v1/tema/library/collections/{collection_id}/movies/{movie_id}.
- afiseaza “SUCCESS: Film sters din colectie” la 2xx sau erorile specifice.


Autentificare
- Cookie salvat dupa login, trimis ca header Cookie:.
- JWT obtinut prin get_access, trimis ca header Authorization: Bearer <token>.


De ce acest Parson https://github.com/kgabis/parson

- Header-only -> usor de integrat, fara dependency extern.
- API clar (`json_parse_string`, `json_object_get_*`).
- Permite serializare rapida pentru corpuri POST.
- Era recomandat in enuntul temei


Tratare erori

- Verific cod HTTP (200-299 = succes).
- Mesaje dedicate pentru 400, 401/403, 404.

Fisiere principale

- `client.c` - logica de comanda.
- `helper.c` - socket & utilitare.
- `request.c` - genereaza sabloane GET/POST.
- `buffer.c` - acumuleaza raspunsul de la server.
