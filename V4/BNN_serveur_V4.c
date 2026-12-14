#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <netinet/in.h>

#define PORT 5000
#define TAILLE_BUF 256

/* Lit un message complet jusqu'au caractère nul '\0' */
static int lire_message(int sock, char *buf, size_t taille)
{
    size_t pos = 0;
    while (pos + 1 < taille)
    {
        char c;
        ssize_t n = recv(sock, &c, 1, 0);
        if (n <= 0)
            return -1;
        buf[pos++] = c;
        if (c == '\0')
            return 0;
    }
    buf[taille - 1] = '\0';
    return 0;
}

/* Envoie un message complet avec son '\0' final */
static int envoyer_message(int sock, const char *msg)
{
    size_t len = strlen(msg) + 1;
    size_t total = 0;
    while (total < len)
    {
        ssize_t n = send(sock, msg + total, len - total, MSG_NOSIGNAL);
        if (n <= 0)
            return -1;
        total += (size_t)n;
    }
    return 0;
}

/* Handler SIGCHLD : nettoie les processus fils terminés pour éviter les zombies */
static void nettoyer_fils(int sig)
{
    (void)sig;
    while (waitpid(-1, NULL, WNOHANG) > 0)
    {
    }
}

/* Fonction exécutée uniquement par le processus fils pour arbitrer une partie */
static void arbitrer_partie(int sockJ1, int sockJ2, int num_partie)
{
    char buf[TAILLE_BUF];

    /* 1. Attribution des rôles */
    if (envoyer_message(sockJ1, "start 1") < 0 ||
        envoyer_message(sockJ2, "start 2") < 0)
    {
        fprintf(stderr, "[Partie %d] Erreur lors de l'envoi de start.\n", num_partie);
        close(sockJ1);
        close(sockJ2);
        exit(EXIT_FAILURE);
    }
    printf("[Partie %d] 'start 1' et 'start 2' envoyes.\n", num_partie);

    int actif = sockJ1;
    int passif = sockJ2;
    const char *nom_actif = "J1";
    const char *nom_passif = "J2";

    /* 2. Boucle de relais tour par tour */
    while (1)
    {
        if (lire_message(actif, buf, sizeof(buf)) < 0)
        {
            printf("[Partie %d] %s s'est deconnecte.\n", num_partie, nom_actif);
            break;
        }
        printf("[Partie %d] [%s -> %s] : '%s'\n", num_partie, nom_actif, nom_passif, buf);

        if (envoyer_message(passif, buf) < 0)
        {
            printf("[Partie %d] Erreur d'envoi vers %s.\n", num_partie, nom_passif);
            break;
        }

        /* Si fin de partie annoncée, on arrête après avoir relayé au vainqueur */
        if (strcmp(buf, "1wins") == 0 || strcmp(buf, "2wins") == 0)
        {
            printf("[Partie %d] Fin de partie (%s).\n", num_partie, buf);
            break;
        }

        /* Inversion des rôles pour le tour suivant */
        int tmp_sock = actif;
        actif = passif;
        passif = tmp_sock;

        const char *tmp_nom = nom_actif;
        nom_actif = nom_passif;
        nom_passif = tmp_nom;
    }

    /* 3. Fermeture des sockets de la partie et fin du processus fils */
    close(sockJ1);
    close(sockJ2);
    printf("[Partie %d] Sockets fermees, fin du processus fils (PID %d).\n", num_partie, getpid());
    exit(EXIT_SUCCESS);
}

int main(void)
{
    /* Active le nettoyage automatique des processus fils terminés */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = nettoyer_fils;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART; /* Évite que accept() échoue lors de la mort d'un fils */
    if (sigaction(SIGCHLD, &sa, NULL) < 0)
    {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    int sock_ecoute = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_ecoute < 0)
    {
        perror("socket");
        return EXIT_FAILURE;
    }

    int opt = 1;
    setsockopt(sock_ecoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(PORT);

    if (bind(sock_ecoute, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        close(sock_ecoute);
        return EXIT_FAILURE;
    }

    if (listen(sock_ecoute, 10) < 0)
    {
        perror("listen");
        close(sock_ecoute);
        return EXIT_FAILURE;
    }

    printf("===== SERVEUR BNN V4 (MULTIPROCESSUS) EN ECOUTE SUR PORT %d =====\n", PORT);

    int num_partie = 0;

    /* Boucle infinie du processus père : accepte les paires et délègue */
    while (1)
    {
        num_partie++;
        printf("\n[Pere] En attente du Joueur 1 (Partie %d)...\n", num_partie);
        int sockJ1 = accept(sock_ecoute, NULL, NULL);
        if (sockJ1 < 0)
        {
            perror("accept J1");
            continue;
        }
        printf("[Pere] Joueur 1 connecte (Partie %d).\n", num_partie);

        printf("[Pere] En attente du Joueur 2 (Partie %d)...\n", num_partie);
        int sockJ2 = accept(sock_ecoute, NULL, NULL);
        if (sockJ2 < 0)
        {
            perror("accept J2");
            close(sockJ1);
            continue;
        }
        printf("[Pere] Joueur 2 connecte (Partie %d). Lancement du fork()...\n", num_partie);

        pid_t pid = fork();
        if (pid < 0)
        {
            perror("fork");
            close(sockJ1);
            close(sockJ2);
            continue;
        }

        if (pid == 0)
        {
            /* --- PROCESSUS FILS --- */
            close(sock_ecoute); /* Le fils n'accepte pas de nouveaux clients */
            arbitrer_partie(sockJ1, sockJ2, num_partie);
        }
        else
        {
            /* --- PROCESSUS PERE --- */
            close(sockJ1); /* Le père ferme ses copies des sockets de dialogue */
            close(sockJ2);
            printf("[Pere] Partie %d deleguee au fils PID %d.\n", num_partie, pid);
        }
    }

    close(sock_ecoute);
    return EXIT_SUCCESS;
}