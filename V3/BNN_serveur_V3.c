#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>

#define MAX_SPEC 16
#define BUF_SZ 512

/* Envoie une ligne terminée par '\n' sur le descripteur fd */
static void send_line(int fd, const char *s) {
    char buf[BUF_SZ];
    int n = snprintf(buf, sizeof(buf), "%s\n", s);
    if (fd >= 0 && n > 0) send(fd, buf, (size_t)n, 0);
}

/* Diffuse un message d'observation à tous les spectateurs connectés */
static void broadcast_spec(int spec[], int nspec, const char *msg) {
    for (int i = 0; i < nspec; i++)
        if (spec[i] >= 0) send_line(spec[i], msg);
}

/* Attend une ligne du joueur actif tout en surveillant les nouveaux spectateurs
   et les déconnexions grâce à select() */
static int recv_line(int sender, int listen_fd, int j1, int j2,
                     int spec[], int *nspec, char *out, size_t sz) {
    while (1) {
        fd_set rfds;
        int maxfd = listen_fd;
        FD_ZERO(&rfds);
        FD_SET(listen_fd, &rfds);
        FD_SET(sender, &rfds);
        if (sender > maxfd) maxfd = sender;
        for (int i = 0; i < *nspec; i++) {
            if (spec[i] >= 0) {
                FD_SET(spec[i], &rfds);
                if (spec[i] > maxfd) maxfd = spec[i];
            }
        }
        if (select(maxfd + 1, &rfds, NULL, NULL, NULL) <= 0) return -1;

        /* Nouvelle connexion entrante : acceptée comme spectateur si la partie a 2 joueurs */
        if (FD_ISSET(listen_fd, &rfds)) {
            int c = accept(listen_fd, NULL, NULL);
            if (c >= 0) {
                if (j1 >= 0 && j2 >= 0 && *nspec < MAX_SPEC) {
                    spec[(*nspec)++] = c;
                    send_line(c, "spectator");
                } else close(c);
            }
        }

        /* Détecte et retire les spectateurs qui se déconnectent */
        for (int i = 0; i < *nspec; i++) {
            if (spec[i] >= 0 && FD_ISSET(spec[i], &rfds)) {
                char tmp[8];
                if (recv(spec[i], tmp, sizeof(tmp), MSG_PEEK) <= 0) {
                    close(spec[i]);
                    spec[i] = spec[--(*nspec)];
                    i--;
                }
            }
        }

        /* Lecture du message envoyé par le joueur dont c'est le tour */
        if (FD_ISSET(sender, &rfds)) {
            ssize_t r = recv(sender, out, sz - 1, 0);
            if (r <= 0) return 0;
            out[r] = '\0';
            out[strcspn(out, "\r\n")] = '\0';
            if (out[0] != '\0') return 1;
        }
    }
}

int main(int argc, char **argv) {
    int port = (argc >= 2) ? atoi(argv[1]) : 5000;
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    /* Écoute sur toutes les interfaces (INADDR_ANY) sur le port choisi */
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons((uint16_t)port);
    bind(srv, (struct sockaddr *)&addr, sizeof(addr));
    listen(srv, 16);

    while (1) {
        int spec[MAX_SPEC], nspec = 0;

        /* Connexion et attribution des rôles des deux joueurs */
        int j1 = accept(srv, NULL, NULL);
        if (j1 < 0) continue;
        send_line(j1, "start 1");

        int j2 = accept(srv, NULL, NULL);
        if (j2 < 0) { close(j1); continue; }
        send_line(j2, "start 2");

        /* Boucle principale de la partie : relais J1 <-> J2 et diffusion aux spectateurs */
        int turn_j1 = 1;
        while (1) {
            char msg[BUF_SZ], obs[BUF_SZ + 16];
            int src = turn_j1 ? j1 : j2;
            int dst = turn_j1 ? j2 : j1;
            const char *tag = turn_j1 ? "J1" : "J2";

            int st = recv_line(src, srv, j1, j2, spec, &nspec, msg, sizeof(msg));
            if (st <= 0) break;

            send_line(dst, msg);
            snprintf(obs, sizeof(obs), "obs %s %s", tag, msg);
            broadcast_spec(spec, nspec, obs);

            if (strcmp(msg, "1wins") == 0 || strcmp(msg, "2wins") == 0) break;
            turn_j1 = !turn_j1;
        }

        /* Fermeture propre des sockets de la partie en cours */
        close(j1);
        close(j2);
        for (int i = 0; i < nspec; i++) close(spec[i]);
    }
    close(srv);
    return 0;
}