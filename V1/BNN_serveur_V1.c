#include <stdio.h>
#include <stdlib.h>     /* exit, atoi, rand, srand */
#include <unistd.h>     /* close */
#include <time.h>       /* time */
#include <ctype.h>      /* isspace */
#include <sys/socket.h> /* socket, bind, listen, accept, send, recv */
#include <string.h>     /* memset, strlen, strcmp, strncmp, memmove */
#include <netinet/in.h> /* struct sockaddr_in, htons, htonl */
#include "jeu_V1.h"     /* Fonctions du moteur de jeu (grilles, tirs, bateaux) */

#define PORT 5000      /* Port d'écoute par défaut */
#define LG_MESSAGE 256 /* Taille maximale d'un message échangé */

/*
 * Lit un message complet octet par octet jusqu'au caractère nul '\0'.
 * Retourne 0 si le message est complet, -1 en cas de déconnexion ou d'erreur.
 */
static int lire_message(int sock, char *buf, size_t taille_buf)
{
    size_t pos = 0;

    while (pos + 1 < taille_buf)
    {
        ssize_t n = recv(sock, &buf[pos], 1, 0);
        if (n <= 0)
            return -1; /* Client déconnecté ou erreur réseau */

        if (buf[pos] == '\0')
            return 0; /* Fin de chaîne atteinte : message complet */

        pos++;
    }
    return -1; /* Message trop long pour le buffer */
}

/*
 * Envoie la totalité d'une chaîne de caractères, y compris son '\0' final.
 * L'option MSG_NOSIGNAL évite le crash du serveur (SIGPIPE) si le client coupe.
 */
static int envoyer_message(int sock, const char *msg)
{
    size_t longueur = strlen(msg) + 1; /* +1 pour inclure le '\0' */
    size_t total = 0;

    while (total < longueur)
    {
        ssize_t n = send(sock, msg + total, longueur - total, MSG_NOSIGNAL);
        if (n <= 0)
            return -1;

        total += (size_t)n;
    }
    return 0;
}

/*
 * Supprime les espaces et sauts de ligne au début et à la fin d'une chaîne.
 */
static void nettoyer_chaine(char *chaine)
{
    char *debut = chaine;
    while (*debut != '\0' && isspace((unsigned char)*debut))
        debut++;

    char *fin = debut + strlen(debut);
    while (fin > debut && isspace((unsigned char)*(fin - 1)))
        fin--;
    *fin = '\0';

    if (debut != chaine)
        memmove(chaine, debut, strlen(debut) + 1);
}

/*
 * Crée, configure et met en écoute la socket TCP principale du serveur.
 * Quitte le programme en cas d'erreur critique au démarrage.
 */
static int creer_socket_ecoute(int port)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
    {
        perror("setsockopt");
        close(sock);
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);

    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    {
        perror("bind");
        close(sock);
        exit(EXIT_FAILURE);
    }

    if (listen(sock, 5) < 0)
    {
        perror("listen");
        close(sock);
        exit(EXIT_FAILURE);
    }

    return sock;
}

int main(int argc, char *argv[])
{
    int port = PORT;
    if (argc == 2)
    {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535)
        {
            fprintf(stderr, "Port invalide : %s\n", argv[1]);
            return EXIT_FAILURE;
        }
    }

    /* Initialisation unique du générateur de nombres aléatoires */
    srand((unsigned int)time(NULL));

    int socketEcoute = creer_socket_ecoute(port);
    printf("Serveur en ecoute sur le port %d...\n", port);

    /* Boucle principale : permet d'enchaîner plusieurs parties successives */
    while (1)
    {
        printf("\nAttente de la connexion d'un joueur (Joueur 1 - client)...\n");

        int socketDialogue = accept(socketEcoute, NULL, NULL);
        if (socketDialogue < 0)
        {
            perror("accept");
            break;
        }
        printf("Client connecte !\n");

        /* Initialisation des grilles du serveur (Joueur 2) et compteurs de partie */
        char grilleBateaux[TAILLE][TAILLE];
        char grilleTirs[TAILLE][TAILLE];
        int dernierTirServeur = -1;
        int nbCoupsClient = 0;
        int nbTouchesClient = 0;
        int nbRatesClient = 0;

        initialiser_grille(grilleBateaux);
        initialiser_grille(grilleTirs);
        placer_bateaux(grilleBateaux);

        printf("\n=== Grilles initiales du Serveur (Joueur 2) ===\n");
        afficher_grilles(grilleBateaux, grilleTirs);

        /* Envoi du signal de départ "start" au client */
        if (envoyer_message(socketDialogue, "start") < 0)
        {
            perror("send start");
            close(socketDialogue);
            continue;
        }
        printf("Message 'start' envoye au client.\n");

        /* Boucle des tours de jeu de la partie en cours */
        while (1)
        {
            char messageRecu[LG_MESSAGE] = {0};

            /* Étape 1 : Réception du message du client */
            if (lire_message(socketDialogue, messageRecu, LG_MESSAGE) < 0)
            {
                printf("Client deconnecte ou message incomplet.\n");
                break;
            }
            nettoyer_chaine(messageRecu);
            printf("\nMessage recu du client : '%s'\n", messageRecu);

            /* Commande d'abandon éventuelle du client */
            if (strcmp(messageRecu, "quit") == 0)
            {
                printf("Abandon du client apres %d coup(s).\n", nbCoupsClient);
                break;
            }

            /* Étape 2 : Si le client annonce "2wins", le serveur a gagné */
            if (strcmp(messageRecu, "2wins") == 0)
            {
                if (dernierTirServeur != -1)
                    maj_grille_tirs(grilleTirs, dernierTirServeur, TOUCHE);

                afficher_grilles(grilleBateaux, grilleTirs);
                printf(">>> VICTOIRE DU SERVEUR (JOUEUR 2) ! Client : %d coups (%d touches, %d rates). <<<\n",
                       nbCoupsClient, nbTouchesClient, nbRatesClient);
                break;
            }

            /* Étape 3 : Extraction du coup adverse ("<case>" au tour 1, ou "continue <case> <res>") */
            int caseClient = 0;
            char resultatPrecedent[20] = "";

            if (strncmp(messageRecu, "continue ", 9) == 0)
            {
                if (sscanf(messageRecu, "continue %d %19s", &caseClient, resultatPrecedent) != 2 ||
                    caseClient < 1 || caseClient > NB_CASES ||
                    (strcmp(resultatPrecedent, "touche") != 0 && strcmp(resultatPrecedent, "rate") != 0))
                {
                    printf("Message 'continue' invalide : '%s'\n", messageRecu);
                    break;
                }

                if (dernierTirServeur != -1)
                {
                    char symbole = (strcmp(resultatPrecedent, "touche") == 0) ? TOUCHE : RATE;
                    maj_grille_tirs(grilleTirs, dernierTirServeur, symbole);
                }
            }
            else
            {
                caseClient = verifier_format_case(messageRecu);
                if (caseClient == 0)
                {
                    printf("Message invalide au tour 1 : '%s'\n", messageRecu);
                    break;
                }
            }

            /* Étape 4 : Application du tir du client et mise à jour des compteurs */
            char etatTir = recevoir_tir(grilleBateaux, caseClient);
            const char *texteResultat = (etatTir == TOUCHE) ? "touche" : "rate";
            nbCoupsClient++;
            if (etatTir == TOUCHE)
                nbTouchesClient++;
            else
                nbRatesClient++;

            printf("Tir recu du client (Joueur 1) : case %d -> %s (coup #%d)\n",
                   caseClient, texteResultat, nbCoupsClient);

            /* Étape 5 : Vérification de défaite du serveur (tous ses bateaux coulés) */
            if (tous_bateaux_coules(grilleBateaux))
            {
                afficher_grilles(grilleBateaux, grilleTirs);
                envoyer_message(socketDialogue, "1wins");
                printf(">>> VICTOIRE DU CLIENT (JOUEUR 1) en %d coups (%d touches, %d rates) ! <<<\n",
                       nbCoupsClient, nbTouchesClient, nbRatesClient);
                break;
            }

            /* Étape 6 : Choix d'une riposte aléatoire disponible et mémorisation */
            dernierTirServeur = tir_aleatoire(grilleTirs);
            if (dernierTirServeur == 0)
            {
                printf("Plus aucune case disponible pour tirer.\n");
                break;
            }
            memoriser_tir(grilleTirs, dernierTirServeur);
            afficher_grilles(grilleBateaux, grilleTirs);

            /* Étape 7 : Envoi du tir serveur + résultat du tir client ("continue <case> <res>") */
            char messageEnvoi[LG_MESSAGE];
            snprintf(messageEnvoi, LG_MESSAGE, "continue %d %s", dernierTirServeur, texteResultat);
            if (envoyer_message(socketDialogue, messageEnvoi) < 0)
            {
                perror("send tir serveur");
                break;
            }
            printf("Tir envoye par le serveur (Joueur 2) : '%s'\n", messageEnvoi);
        }

        /* Fermeture de la session avec ce client avant d'attendre le suivant */
        close(socketDialogue);
        printf("Socket de dialogue fermee. Retour en attente d'une connexion.\n");
    }

    close(socketEcoute);
    return 0;
}