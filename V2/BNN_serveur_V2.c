#include <stdio.h>
#include <stdlib.h> /* pour exit, rand, srand, strtol */
#include <unistd.h> /* pour close */
#include <time.h>   /* pour time */
#include <ctype.h>  /* pour isspace */
#include <errno.h>  /* pour errno */
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>     /* pour memset, strlen, strcmp, strncmp */
#include <netinet/in.h> /* pour struct sockaddr_in, htons, htonl */
#include <arpa/inet.h>  /* pour inet_ntoa */
// [V1] Le serveur ne gère plus les grilles en V2 (il est arbitre entre 2 clients)
// #include "jeu_V1.h" /* Fonctions communes de jeu (grilles, tirs, bateaux) */

#define PORT 5000      /* Port commun défini pour le projet */
#define LG_MESSAGE 256 /* Taille maximale des messages échangés */

// Recevoir un message complet (jusqu'au caractère '\0')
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

// Envoyer un message complet (avec le caractère '\0')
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
    // [V1] Un seul client se connectait en V1 :
    // int socketDialogue;
    // [V2] Deux clients se connectent (Joueur 1 et Joueur 2) :
    int socketJ1;
    int socketJ2;

    struct sockaddr_in pointDeRencontreLocal;
    struct sockaddr_in pointDeRencontreDistant;
    socklen_t longueurAdresse;

    char messageRecu[LG_MESSAGE];
    char messageEnvoi[LG_MESSAGE];
    // int lus, envoyes;

    // [V1] Le serveur ne tire plus au hasard en V2 :
    // srand((unsigned int)time(NULL));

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
    printf("Serveur BNN V2 (Arbitre) en écoute passive...\n");

    /* Boucle principale : le serveur reste actif pour accueillir de nouvelles parties */
    while (1)
    {
        // [V1] Ancienne connexion unique en V1 :
        // printf("\nAttente de la connexion d'un joueur (Joueur 1 - client)...\n");
        // longueurAdresse = sizeof(pointDeRencontreDistant);
        // socketDialogue = accept(socketEcoute, (struct sockaddr *)&pointDeRencontreDistant, &longueurAdresse);
        // if (socketDialogue < 0)
        // {
        //     perror("accept");
        //     close(socketEcoute);
        //     exit(-4);
        // }
        // printf("Client connecté !\n");

        // [V2] Attente de la connexion du Joueur 1 (1er client)
        printf("\nAttente de la connexion du Joueur 1 (Client 1)...\n");
        longueurAdresse = sizeof(pointDeRencontreDistant);
        socketJ1 = accept(socketEcoute, (struct sockaddr *)&pointDeRencontreDistant, &longueurAdresse);
        if (socketJ1 < 0)
        {
            perror("accept J1");
            close(socketEcoute);
            exit(-4);
        }
        printf("Joueur 1 connecté !\n");

        // [V2] Attente de la connexion du Joueur 2 (2e client)
        printf("Attente de la connexion du Joueur 2 (Client 2)...\n");
        longueurAdresse = sizeof(pointDeRencontreDistant);
        socketJ2 = accept(socketEcoute, (struct sockaddr *)&pointDeRencontreDistant, &longueurAdresse);
        if (socketJ2 < 0)
        {
            perror("accept J2");
            close(socketJ1);
            close(socketEcoute);
            exit(-5);
        }
        printf("Joueur 2 connecté ! Lancement de la partie.\n");

        // [V1] Ancienne gestion des grilles côté serveur (inutile en V2 car le serveur est arbitre) :
        // char grilleBateaux[TAILLE][TAILLE];
        // char grilleTirs[TAILLE][TAILLE];
        // int dernierTirServeur = -1;
        // initialiser_grille(grilleBateaux);
        // initialiser_grille(grilleTirs);
        // placer_bateaux(grilleBateaux);
        // printf("\n=== Grilles initiales du Serveur (Joueur 2) ===\n");
        // afficher_grilles(grilleBateaux, grilleTirs);

        // [V1] Ancien envoi de "start" :
        // snprintf(messageEnvoi, LG_MESSAGE, "start");
        // if (envoyer_message(socketDialogue, messageEnvoi) < 0)
        // {
        //     perror("send start");
        //     close(socketDialogue);
        //     continue;
        // }
        // printf("Message '%s' envoyé au client.\n", messageEnvoi);

        // [V2] Envoi de "start 1" au Joueur 1 et "start 2" au Joueur 2
        snprintf(messageEnvoi, LG_MESSAGE, "start 1");
        if (envoyer_message(socketJ1, messageEnvoi) < 0)
        {
            perror("send start 1");
            close(socketJ1);
            close(socketJ2);
            continue;
        }
        printf("Message '%s' envoyé au Joueur 1.\n", messageEnvoi);

        snprintf(messageEnvoi, LG_MESSAGE, "start 2");
        if (envoyer_message(socketJ2, messageEnvoi) < 0)
        {
            perror("send start 2");
            close(socketJ1);
            close(socketJ2);
            continue;
        }
        printf("Message '%s' envoyé au Joueur 2.\n", messageEnvoi);

        /* Boucle d'échange de la partie en cours */
        while (1)
        {
            // [V1] Ancienne boucle où le serveur jouait lui-même contre le client :
            // memset(messageRecu, 0, LG_MESSAGE);
            // if (lire_message(socketDialogue, messageRecu, LG_MESSAGE) < 0)
            // {
            //     printf("Client deconnecte ou message incomplet.\n");
            //     break;
            // }
            // nettoyerChaine(messageRecu);
            // printf("\nMessage reçu du client : '%s'\n", messageRecu);
            //
            // if (strcmp(messageRecu, "2wins") == 0)
            // {
            //     if (dernierTirServeur != -1)
            //     {
            //         maj_grille_tirs(grilleTirs, dernierTirServeur, TOUCHE);
            //     }
            //     afficher_grilles(grilleBateaux, grilleTirs);
            //     printf(">>> VICTOIRE DU SERVEUR (JOUEUR 2) ! <<<\n");
            //     break;
            // }
            //
            // int caseClient = 0;
            // char resultatPrecedent[20] = "";
            // if (strncmp(messageRecu, "continue ", 9) == 0)
            // {
            //     if (sscanf(messageRecu, "continue %d %19s", &caseClient, resultatPrecedent) != 2)
            //     {
            //         printf("Message 'continue' mal formé : '%s'\n", messageRecu);
            //         break;
            //     }
            //     if (caseClient < 1 || caseClient > NB_CASES)
            //     {
            //         printf("Case reçue hors plage (1-%d) : %d\n", NB_CASES, caseClient);
            //         break;
            //     }
            //     if (dernierTirServeur != -1)
            //     {
            //         char symbole = (strcmp(resultatPrecedent, "touche") == 0) ? TOUCHE : RATE;
            //         maj_grille_tirs(grilleTirs, dernierTirServeur, symbole);
            //     }
            // }
            // else
            // {
            //     caseClient = verifier_format_case(messageRecu);
            //     if (caseClient == 0)
            //     {
            //         printf("Message reçu invalide ou hors plage (1-%d) : '%s'\n", NB_CASES, messageRecu);
            //         continue;
            //     }
            // }
            //
            // char etatTir = recevoir_tir(grilleBateaux, caseClient);
            // const char *texteResultat = (etatTir == TOUCHE) ? "touche" : "rate";
            // printf("Tir reçu du client (Joueur 1) : case %d -> %s\n", caseClient, texteResultat);
            //
            // if (tous_bateaux_coules(grilleBateaux))
            // {
            //     afficher_grilles(grilleBateaux, grilleTirs);
            //     snprintf(messageEnvoi, LG_MESSAGE, "1wins");
            //     if (envoyer_message(socketDialogue, messageEnvoi) < 0)
            //     {
            //         perror("send 1wins");
            //         break;
            //     }
            //     printf(">>> VICTOIRE DU CLIENT (JOUEUR 1) ! Message '%s' envoyé. <<<\n", messageEnvoi);
            //     break;
            // }
            //
            // dernierTirServeur = tir_aleatoire(grilleTirs);
            // if (dernierTirServeur == 0)
            // {
            //     printf("Toutes les cases (1 à %d) ont déjà été tirées par le serveur.\n", NB_CASES);
            //     break;
            // }
            // memoriser_tir(grilleTirs, dernierTirServeur);
            // afficher_grilles(grilleBateaux, grilleTirs);
            //
            // snprintf(messageEnvoi, LG_MESSAGE, "continue %d %s", dernierTirServeur, texteResultat);
            // if (envoyer_message(socketDialogue, messageEnvoi) < 0)
            // {
            //     perror("send tir serveur");
            //     break;
            // }
            // printf("Tir envoyé par le serveur (Joueur 2) : '%s'\n", messageEnvoi);

            // =================================================================
            // [V2] NOUVELLE LOGIQUE ARBITRE : RELAIS ENTRE JOUEUR 1 ET JOUEUR 2
            // =================================================================

            /* 1. Réception du coup/statut du Joueur 1 */
            memset(messageRecu, 0, LG_MESSAGE);
            if (lire_message(socketJ1, messageRecu, LG_MESSAGE) < 0)
            {
                printf("Joueur 1 déconnecté ou message incomplet. Fin de la partie.\n");
                break;
            }
            nettoyerChaine(messageRecu);
            printf("[J1 -> J2] : '%s'\n", messageRecu);

            /* 2. Transmission du message de J1 vers J2 */
            if (envoyer_message(socketJ2, messageRecu) < 0)
            {
                printf("Erreur d'envoi vers Joueur 2 (déconnecté). Fin de la partie.\n");
                break;
            }

            /* 3. Vérification de fin de partie (si J1 annonce 2wins ou 1wins) */
            if (strcmp(messageRecu, "1wins") == 0 || strcmp(messageRecu, "2wins") == 0)
            {
                printf(">>> FIN DE PARTIE (%s) ! <<<\n", messageRecu);
                break;
            }

            /* 4. Réception du coup/statut du Joueur 2 */
            memset(messageRecu, 0, LG_MESSAGE);
            if (lire_message(socketJ2, messageRecu, LG_MESSAGE) < 0)
            {
                printf("Joueur 2 déconnecté ou message incomplet. Fin de la partie.\n");
                break;
            }
            nettoyerChaine(messageRecu);
            printf("[J2 -> J1] : '%s'\n", messageRecu);

            /* 5. Transmission du message de J2 vers J1 */
            if (envoyer_message(socketJ1, messageRecu) < 0)
            {
                printf("Erreur d'envoi vers Joueur 1 (déconnecté). Fin de la partie.\n");
                break;
            }

            /* 6. Vérification de fin de partie (si J2 annonce 1wins ou 2wins) */
            if (strcmp(messageRecu, "1wins") == 0 || strcmp(messageRecu, "2wins") == 0)
            {
                printf(">>> FIN DE PARTIE (%s) ! <<<\n", messageRecu);
                break;
            }
        }

        // [V1] Ancienne fermeture d'une seule socket :
        // close(socketDialogue);
        // printf("Socket de dialogue fermée. Retour en attente d'une nouvelle connexion.\n");

        // [V2] Fermeture des deux sockets de dialogue de la partie terminée
        close(socketJ1);
        close(socketJ2);
        printf("Sockets J1 et J2 fermées. Retour en attente d'une nouvelle partie.\n");
    }

    close(socketEcoute);
    return 0;
}