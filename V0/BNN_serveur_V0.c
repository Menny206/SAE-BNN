#include <stdio.h>
#include <stdlib.h>      /* pour exit, rand, srand, strtol */
#include <unistd.h>      /* pour close */
#include <time.h>        /* pour time */
#include <ctype.h>       /* pour isspace */
#include <errno.h>       /* pour errno */
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>      /* pour memset, strlen */
#include <netinet/in.h>  /* pour struct sockaddr_in, htons, htonl */
#include <arpa/inet.h>   /* pour inet_aton */

#define PORT 5000        /* Port commun défini pour le projet (V0) */
#define LG_MESSAGE 256   /* Taille maximale des messages échangés */
#define NB_CASES 100     /* Grille 10x10 numérotée de 1 à 100 */

/* Nettoie les espaces et retours à la ligne en début/fin de chaîne et vérifie la plage 1..NB_CASES */
static int analyserTir(char *chaine, int *caseTir) {
    char *debut = chaine;
    while (*debut != '\0' && isspace((unsigned char)*debut)) {
        debut++;
    }

    char *fin = debut + strlen(debut);
    while (fin > debut && isspace((unsigned char)*(fin - 1))) {
        fin--;
    }
    *fin = '\0';

    if (*debut == '\0') {
        return 0;
    }

    errno = 0;
    char *endptr = NULL;
    long val = strtol(debut, &endptr, 10);

    if (errno != 0 || endptr == debut || *endptr != '\0') {
        return 0;
    }
    if (val < 1 || val > NB_CASES) {
        return 0;
    }

    *caseTir = (int)val;
    return 1;
}

int main(void) {
    int socketEcoute;
    int socketDialogue;
    struct sockaddr_in pointDeRencontreLocal;
    struct sockaddr_in pointDeRencontreDistant;
    socklen_t longueurAdresse;

    char messageRecu[LG_MESSAGE];
    char messageEnvoi[LG_MESSAGE];
    int lus, envoyes;

    /* Initialisation de la graine aléatoire une seule fois au démarrage */
    srand((unsigned int)time(NULL));

    /* 1. Création de la socket d'écoute TCP/IP */
    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
        perror("socket");
        exit(-1);
    }
    printf("Socket d'écoute créée avec succès (%d).\n", socketEcoute);

    /* Réutilisation rapide de l'adresse/port après redémarrage du serveur */
    int opt = 1;
    if (setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(socketEcoute);
        exit(-1);
    }

    /* 2. Préparation et attachement (bind) sur le port 5000 */
    longueurAdresse = sizeof(pointDeRencontreLocal);
    memset(&pointDeRencontreLocal, 0, longueurAdresse);
    pointDeRencontreLocal.sin_family = AF_INET;
    pointDeRencontreLocal.sin_addr.s_addr = htonl(INADDR_ANY);
    pointDeRencontreLocal.sin_port = htons(PORT);

    if (bind(socketEcoute, (struct sockaddr *)&pointDeRencontreLocal, longueurAdresse) < 0) {
        perror("bind");
        close(socketEcoute);
        exit(-2);
    }
    printf("Socket attachée avec succès sur le port %d.\n", PORT);

    /* 3. Mise en écoute passive */
    if (listen(socketEcoute, 5) < 0) {
        perror("listen");
        close(socketEcoute);
        exit(-3);
    }
    printf("Serveur en écoute passive...\n");

    /* Boucle principale : un serveur reste actif pour accueillir de nouvelles parties */
    while (1) {
        printf("\nAttente de la connexion d'un joueur (Joueur 1 - client)...\n");
        longueurAdresse = sizeof(pointDeRencontreDistant);
        socketDialogue = accept(socketEcoute, (struct sockaddr *)&pointDeRencontreDistant, &longueurAdresse);
        if (socketDialogue < 0) {
            perror("accept");
            close(socketEcoute);
            exit(-4);
        }
        printf("Client connecté !\n");

        /* Réinitialisation de l'historique des cases déjà tirées par le serveur (1 à 100) */
        int dejaTire[NB_CASES + 1] = {0};
        int nbTiresServeur = 0;

        /* Envoi du message de démarrage "start" (avec '\0') */
        snprintf(messageEnvoi, LG_MESSAGE, "start");
        envoyes = send(socketDialogue, messageEnvoi, strlen(messageEnvoi) + 1, 0);
        if (envoyes <= 0) {
            perror("send start");
            close(socketDialogue);
            continue;
        }
        printf("Message '%s' envoyé au client.\n", messageEnvoi);

        /* Boucle d'échange de la partie en cours */
        while (1) {
            memset(messageRecu, 0, LG_MESSAGE);
            lus = recv(socketDialogue, messageRecu, LG_MESSAGE - 1, 0);

            if (lus < 0) {
                perror("recv");
                break; /* On quitte la boucle de partie pour fermer la socket */
            }
            if (lus == 0) {
                printf("Le client s'est déconnecté.\n");
                break; /* Fin de la partie courante, retour à l'attente d'un client */
            }

            messageRecu[lus] = '\0';

            int caseClient = 0;
            if (!analyserTir(messageRecu, &caseClient)) {
                printf("Message reçu invalide ou hors plage (1-%d) : '%s'\n", NB_CASES, messageRecu);
                continue;
            }
            printf("Tir reçu du client (Joueur 1) : case %d\n", caseClient);

            /* Vérifie si toutes les cases ont déjà été tirées par le serveur */
            if (nbTiresServeur >= NB_CASES) {
                printf("Toutes les cases (1 à %d) ont déjà été tirées par le serveur.\n", NB_CASES);
                break;
            }

            /* Choisit une case aléatoire entre 1 et 100 non encore tirée par le serveur */
            int caseServeur;
            do {
                caseServeur = (rand() % NB_CASES) + 1;
            } while (dejaTire[caseServeur] == 1);

            /* Mémorise le tir du serveur */
            dejaTire[caseServeur] = 1;
            nbTiresServeur++;

            /* Formate le numéro de case en chaîne de caractères avec '\0' */
            snprintf(messageEnvoi, LG_MESSAGE, "%d", caseServeur);
            envoyes = send(socketDialogue, messageEnvoi, strlen(messageEnvoi) + 1, 0);
            if (envoyes <= 0) {
                perror("send tir serveur");
                break;
            }
            printf("Tir envoyé par le serveur (Joueur 2) : case %s\n", messageEnvoi);
        }

        /* Fermeture de la socket de dialogue à la fin de la partie, sans quitter le serveur */
        close(socketDialogue);
        printf("Socket de dialogue fermée. Retour en attente d'une nouvelle connexion.\n");
    }

    close(socketEcoute);
    return 0;
}