#include <stdio.h>
#include <stdlib.h> /* pour exit, rand, srand, strtol */
#include <unistd.h> /* pour close */
#include <time.h> /* pour time */
#include <ctype.h> /* pour isspace */
#include <errno.h> /* pour errno */
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h> /* pour memset, strlen, strcmp, strncmp */
#include <netinet/in.h> /* pour struct sockaddr_in, htons, htonl */
#include <arpa/inet.h> /* pour inet_ntoa */
#include "jeu_V1.h" /* Fonctions communes de jeu (grilles, tirs, bateaux) */

#define PORT 5000 /* Port commun défini pour le projet */
#define LG_MESSAGE 256 /* Taille maximale des messages échangés */

// Recevoir un message complet
static int lire_message(int sock, char *buf, size_t taille_buf)
{
    size_t pos = 0;

    while (pos + 1 < taille_buf)
    {
        ssize_t n = recv(sock, &buf[pos], 1, 0);

        if (n <= 0)
        {
            return -1;
        }

        if (buf[pos] == '\0')
        {
            return 0;
        }

        pos++;
    }

    return -1;
}

// Envoyer un message complet
static int envoyer_message(int sock, const char *msg)
{
    size_t longueur = strlen(msg) + 1;
    size_t total = 0;

    while (total < longueur)
    {
        ssize_t n = send(sock, msg + total,
                         longueur - total, MSG_NOSIGNAL);

        if (n <= 0)
        {
            return -1;
        }

        total += (size_t)n;
    }

    return 0;
}

/* Nettoie les espaces et retours à la ligne en début/fin de chaîne */
static void nettoyerChaine(char *chaine)
{
    char *debut = chaine;
    while (*debut != '\0' && isspace((unsigned char)*debut))
    {
        debut++;
    }

    char *fin = debut + strlen(debut);
    while (fin > debut && isspace((unsigned char)*(fin - 1)))
    {
        fin--;
    }
    *fin = '\0';

    if (debut != chaine)
    {
        memmove(chaine, debut, strlen(debut) + 1);
    }
}

int main(void)
{
    int socketEcoute;
    int socketDialogue;
    struct sockaddr_in pointDeRencontreLocal;
    struct sockaddr_in pointDeRencontreDistant;
    socklen_t longueurAdresse;

    char messageRecu[LG_MESSAGE];
    char messageEnvoi[LG_MESSAGE];
    // int lus, envoyes;

    /* Initialisation de la graine aléatoire une seule fois au démarrage */
    srand((unsigned int)time(NULL));

    /* 1. Création de la socket d'écoute TCP/IP */
    socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0)
    {
        perror("socket");
    exit(-1);
    }
    printf("Socket d'écoute créée avec succès (%d).\n", socketEcoute);

    /* Réutilisation rapide de l'adresse/port après redémarrage du serveur */
    int opt = 1;
    if (setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
    {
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

    if (bind(socketEcoute, (struct sockaddr *)&pointDeRencontreLocal, longueurAdresse) < 0)
    {
        perror("bind");
        close(socketEcoute);
        exit(-2);
    }
    printf("Socket attachée avec succès sur le port %d.\n", PORT);

    /* 3. Mise en écoute passive */
    if (listen(socketEcoute, 5) < 0)
    {
        perror("listen");
        close(socketEcoute);
        exit(-3);
    }
    printf("Serveur en écoute passive...\n");

    /* Boucle principale : le serveur reste actif pour accueillir de nouvelles parties */
    while (1)
    {
        printf("\nAttente de la connexion d'un joueur (Joueur 1 - client)...\n");
        longueurAdresse = sizeof(pointDeRencontreDistant);
        socketDialogue = accept(socketEcoute, (struct sockaddr *)&pointDeRencontreDistant, &longueurAdresse);
        if (socketDialogue < 0)
        {
            perror("accept");
            close(socketEcoute);
            exit(-4);
        }
        printf("Client connecté !\n");

        /* Initialisation des deux grilles du serveur (Joueur 2) et placement des bateaux */
        char grilleBateaux[TAILLE][TAILLE];
        char grilleTirs[TAILLE][TAILLE];
        int dernierTirServeur = -1; /* Mémorise la dernière case ciblée par le serveur */

        initialiser_grille(grilleBateaux);
        initialiser_grille(grilleTirs);
        placer_bateaux(grilleBateaux);

        printf("\n=== Grilles initiales du Serveur (Joueur 2) ===\n");
        afficher_grilles(grilleBateaux, grilleTirs);

        /* Envoi du message de démarrage "start" (avec '\0') */
        snprintf(messageEnvoi, LG_MESSAGE, "start");
        // Envoi complet du message start
        if (envoyer_message(socketDialogue, messageEnvoi) < 0)
        {
            perror("send start");
            close(socketDialogue);
            continue;
        }
        printf("Message '%s' envoyé au client.\n", messageEnvoi);

        /* Boucle d'échange de la partie en cours */
        while (1)
        {
            memset(messageRecu, 0, LG_MESSAGE);

            // Recevoir le message complet du client
            if (lire_message(socketDialogue, messageRecu, LG_MESSAGE) < 0)
            {
                printf("Client deconnecte ou message incomplet.\n");
                break;
            }
            nettoyerChaine(messageRecu);
            printf("\nMessage reçu du client : '%s'\n", messageRecu);

            /* 1. Cas où le client annonce la victoire du serveur ("2wins") */
            if (strcmp(messageRecu, "2wins") == 0)
            {
                if (dernierTirServeur != -1)
                {
                    maj_grille_tirs(grilleTirs, dernierTirServeur, TOUCHE);
                }
                afficher_grilles(grilleBateaux, grilleTirs);
                printf(">>> VICTOIRE DU SERVEUR (JOUEUR 2) ! <<<\n");
                break;
            }

            /* 2. Décodage du tir reçu : "<case>" au tour 1, ou "continue <case> <touche|rate>" ensuite */
            int caseClient = 0;
            char resultatPrecedent[20] = "";

            if (strncmp(messageRecu, "continue ", 9) == 0)
            {
                if (sscanf(messageRecu, "continue %d %19s", &caseClient, resultatPrecedent) != 2)
                {
                    printf("Message 'continue' mal formé : '%s'\n", messageRecu);
                    break;
                }
                if (caseClient < 1 || caseClient > NB_CASES)
                {
                    printf("Case reçue hors plage (1-%d) : %d\n", NB_CASES, caseClient);
                    break;
                }
                /* Actualise le résultat de notre tir précédent sur notre grille de tirs */
                
                if (dernierTirServeur != -1)
                {
                    char symbole = (strcmp(resultatPrecedent, "touche") == 0) ? TOUCHE : RATE;
                    
                    maj_grille_tirs(grilleTirs, dernierTirServeur, symbole);
                }
            }   
            else
            {
                /* Tour 1 : le client envoie uniquement le numéro de case */
                caseClient = verifier_format_case(messageRecu);
                if (caseClient == 0)
                {
                    printf("Message reçu invalide ou hors plage (1-%d) : '%s'\n", NB_CASES, messageRecu);
                    continue;
                }
            }

            /* 3. Applique le tir du client sur nos bateaux */
            char etatTir = recevoir_tir(grilleBateaux, caseClient);
            const char *texteResultat = (etatTir == TOUCHE) ? "touche" : "rate";
            printf("Tir reçu du client (Joueur 1) : case %d -> %s\n", caseClient, texteResultat);

            /* 4. Vérifie si tous les bateaux du serveur sont coulés */
            if (tous_bateaux_coules(grilleBateaux))
            {
                afficher_grilles(grilleBateaux, grilleTirs);
                snprintf(messageEnvoi, LG_MESSAGE, "1wins");
                if (envoyer_message(socketDialogue, messageEnvoi) < 0)
                {
                    perror("send 1wins");
                    break;
                }
                printf(">>> VICTOIRE DU CLIENT (JOUEUR 1) ! Message '%s' envoyé. <<<\n", messageEnvoi);
                break;
            }

            /* 5. Choisit un tir aléatoire disponible et le mémorise */
            dernierTirServeur = tir_aleatoire(grilleTirs);
            if (dernierTirServeur == 0)
            {
                printf("Toutes les cases (1 à %d) ont déjà été tirées par le serveur.\n", NB_CASES);
                break;
            }
            memoriser_tir(grilleTirs, dernierTirServeur);

            /* Affiche les grilles mises à jour avant l'envoi */
            afficher_grilles(grilleBateaux, grilleTirs);

            /* 6. Envoie "continue <case_serveur> <touche|rate>" avec '\0' */
            snprintf(messageEnvoi, LG_MESSAGE, "continue %d %s", dernierTirServeur, texteResultat);
            if (envoyer_message(socketDialogue, messageEnvoi) < 0)
            {
                perror("send tir serveur");
                break;
            }
            printf("Tir envoyé par le serveur (Joueur 2) : '%s'\n", messageEnvoi);
        }

        /* Fermeture de la socket de dialogue à la fin de la partie, sans quitter le serveur */
        close(socketDialogue);
        printf("Socket de dialogue fermée. Retour en attente d'une nouvelle connexion.\n");
    }

    close(socketEcoute);
    return 0;
}