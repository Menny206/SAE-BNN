/* =========================================================================
 * FICHIER : BNN_client_V4.c
 * ROLE    : Client de la Bataille Navale en Reseau (Version 4)
 *           Se connecte au serveur V4, recoit son role ("start 1" ou
 *           "start 2") et joue tour par tour en TCP.
 * ========================================================================= */

#include <arpa/inet.h>  /* inet_pton(), htons() */
#include <netinet/in.h> /* struct sockaddr_in, AF_INET */
#include <stdio.h>      /* printf(), fprintf(), fgets(), snprintf(), sscanf() */
#include <stdlib.h>     /* atoi(), srand(), EXIT_SUCCESS, EXIT_FAILURE */
#include <string.h>     /* memset(), strlen(), strcmp(), strchr(), strcspn() */
#include <sys/socket.h> /* socket(), connect(), send(), recv() */
#include <unistd.h>     /* close(), getpid() */
#include <time.h>       /* time() */

#include "jeu_V4.h"

#define TAILLE_BUF 256

/*
 * Lit un message complet termine par '\0' depuis la socket TCP.
 * Retourne 0 si tout est lu, -1 si erreur ou deconnexion.
 */
static int lire_message(int sock, char *buf, size_t taille_buf)
{
    size_t pos = 0;

    while (pos + 1 < taille_buf)
    {
        ssize_t n = recv(sock, &buf[pos], 1, 0);
        if (n <= 0)
            return -1; /* Serveur deconnecte ou erreur */

        if (buf[pos] == '\0')
            return 0; /* Fin de chaine atteinte */

        pos++;
    }

    buf[taille_buf - 1] = '\0';
    return -1; /* Message trop long pour le buffer */
}

/*
 * Envoie la totalite d'une chaine de caracteres avec son '\0' final.
 * Retourne 0 si succes, -1 si erreur.
 */
static int envoyer_message(int sock, const char *msg)
{
    size_t longueur = strlen(msg) + 1; /* +1 pour envoyer aussi le '\0' */
    size_t total = 0;

    while (total < longueur)
    {
        ssize_t n = send(sock, msg + total, longueur - total, 0);
        if (n <= 0)
            return -1;

        total += (size_t)n;
    }
    return 0;
}

/*
 * Vide le reste de la ligne clavier si l'utilisateur a tape trop de caracteres.
 */
static void vider_stdin(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
    }
}

/*
 * Demande au joueur un numero de case valide (1..100) et pas encore joue.
 */
static int choisir_case_valide(char grille_tirs[TAILLE][TAILLE])
{
    char saisie[TAILLE_BUF];

    while (1)
    {
        printf("\nChoisissez une case (1 a %d) : ", NB_CASES);
        fflush(stdout);

        if (fgets(saisie, sizeof(saisie), stdin) == NULL)
            return -1;

        /* Nettoie le retour a la ligne '\n' */
        if (strchr(saisie, '\n') == NULL)
            vider_stdin();
        else
            saisie[strcspn(saisie, "\n")] = '\0';

        /* Verifie que le numero est entre 1 et 100 */
        int num = verifier_format_case(saisie);
        if (num < 1 || num > NB_CASES)
        {
            printf("Case invalide ! Choisissez un numero entre 1 et %d.\n", NB_CASES);
            continue;
        }

        /* Verifie que la case n'a pas deja ete ciblee */
        if (!case_disponible(grille_tirs, num))
        {
            printf("Cette case a deja ete jouee !\n");
            continue;
        }

        return num;
    }
}

/* Convertit 'T' ou 'O' en mot protocole ("touche" ou "rate") */
static const char *resultat_vers_mot(char res)
{
    return (res == TOUCHE) ? "touche" : "rate";
}

/* Convertit "touche" ou "rate" en symbole de grille ('T' ou 'O') */
static char mot_vers_resultat(const char *mot)
{
    if (strcmp(mot, "touche") == 0)
        return TOUCHE;
    return RATE;
}

int main(int argc, char *argv[])
{
    /* Verification des arguments : ./client_V4 <ip> <port> */
    if (argc != 3)
    {
        fprintf(stderr, "USAGE : %s <ip_serveur> <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *ip_serveur = argv[1];
    int port = atoi(argv[2]);

    /* 1. Creation de la socket TCP et connexion au serveur */
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror("socket");
        return EXIT_FAILURE;
    }

    struct sockaddr_in addr_serveur;
    memset(&addr_serveur, 0, sizeof(addr_serveur));
    addr_serveur.sin_family = AF_INET;
    addr_serveur.sin_port = htons((uint16_t)port);

    if (inet_pton(AF_INET, ip_serveur, &addr_serveur.sin_addr) <= 0)
    {
        fprintf(stderr, "Adresse IP invalide : %s\n", ip_serveur);
        close(sock);
        return EXIT_FAILURE;
    }

    if (connect(sock, (struct sockaddr *)&addr_serveur, sizeof(addr_serveur)) < 0)
    {
        perror("connect");
        close(sock);
        return EXIT_FAILURE;
    }
    printf("Connecte au serveur %s:%d !\n", ip_serveur, port);

    /* 2. Reception du role envoye par le serveur ("start 1" ou "start 2") */
    char buf[TAILLE_BUF];
    printf("En attente d'un adversaire...\n");
    if (lire_message(sock, buf, sizeof(buf)) < 0)
    {
        fprintf(stderr, "Erreur reception start\n");
        close(sock);
        return EXIT_FAILURE;
    }

    int numero_joueur = 0;
    if (strcmp(buf, "start 1") == 0)
        numero_joueur = 1;
    else if (strcmp(buf, "start 2") == 0)
        numero_joueur = 2;
    else
    {
        fprintf(stderr, "Message inattendu : '%s'\n", buf);
        close(sock);
        return EXIT_FAILURE;
    }

    const char *msg_ma_victoire = (numero_joueur == 1) ? "1wins" : "2wins";
    const char *msg_victoire_adverse = (numero_joueur == 1) ? "2wins" : "1wins";

    printf("===== BATAILLE NAVALE V4 (JOUEUR %d) =====\n", numero_joueur);

    /* 3. Initialisation des grilles et placement des bateaux */
    char grille_bateaux[TAILLE][TAILLE];
    char grille_tirs[TAILLE][TAILLE];

    initialiser_grille(grille_bateaux);
    initialiser_grille(grille_tirs);

    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());
    placer_bateaux(grille_bateaux);
    afficher_grilles(grille_bateaux, grille_tirs);

    int premier_tour = 1;
    char resultat_tir_adverse = RATE;

    /* Si je suis Joueur 2, j'attends le premier tir du Joueur 1 */
    if (numero_joueur == 2)
    {
        printf("\nEn attente du premier tir du Joueur 1...\n");
        if (lire_message(sock, buf, sizeof(buf)) < 0)
        {
            close(sock);
            return EXIT_FAILURE;
        }

        int case_j1 = verifier_format_case(buf);
        if (case_j1 < 1 || case_j1 > NB_CASES)
        {
            close(sock);
            return EXIT_FAILURE;
        }

        /* Applique le tir de J1 sur ma grille de bateaux */
        resultat_tir_adverse = recevoir_tir(grille_bateaux, case_j1);
        printf("Tir du Joueur 1 en %d -> %s\n",
               case_j1, resultat_vers_mot(resultat_tir_adverse));
        afficher_grilles(grille_bateaux, grille_tirs);

        premier_tour = 0;
    }

    /* 4. Boucle principale de jeu (tour par tour) */
    while (1)
    {
        /* Choix de ma case d'attaque */
        int ma_case = choisir_case_valide(grille_tirs);
        if (ma_case < 0)
            break;

        memoriser_tir(grille_tirs, ma_case);

        /* Construction du message : "<case>" au 1er tour de J1, sinon "continue <case> <res>" */
        char msg_envoi[TAILLE_BUF];
        if (premier_tour)
        {
            snprintf(msg_envoi, sizeof(msg_envoi), "%d", ma_case);
            premier_tour = 0;
        }
        else
        {
            snprintf(msg_envoi, sizeof(msg_envoi), "continue %d %s",
                     ma_case, resultat_vers_mot(resultat_tir_adverse));
        }

        if (envoyer_message(sock, msg_envoi) < 0)
            break;
        printf("Message envoye : %s\n", msg_envoi);

        /* 5. Reception de la reponse de l'adversaire */
        printf("\nEn attente du coup de l'adversaire...\n");
        if (lire_message(sock, buf, sizeof(buf)) < 0)
            break;
        printf("Message recu : %s\n", buf);

        /* Cas 1 : L'adversaire annonce que j'ai gagne */
        if (strcmp(buf, msg_ma_victoire) == 0)
        {
            maj_grille_tirs(grille_tirs, ma_case, TOUCHE);
            afficher_grilles(grille_bateaux, grille_tirs);
            printf(">>> VICTOIRE DU JOUEUR %d (VOUS) ! <<<\n", numero_joueur);
            break;
        }

        /* Cas 2 : La partie continue ("continue <case_adverse> <touche|rate>") */
        int case_adverse = 0;
        char mot_mon_tir[32] = {0};
        if (sscanf(buf, "continue %d %31s", &case_adverse, mot_mon_tir) == 2)
        {
            /* Met a jour ma grille de tirs */
            maj_grille_tirs(grille_tirs, ma_case, mot_vers_resultat(mot_mon_tir));

            /* Encaisse le nouveau tir de l'adversaire sur ma grille */
            resultat_tir_adverse = recevoir_tir(grille_bateaux, case_adverse);
            printf("Tir de l'adversaire en %d -> %s\n",
                   case_adverse, resultat_vers_mot(resultat_tir_adverse));

            afficher_grilles(grille_bateaux, grille_tirs);

            /* Si tous mes bateaux sont coules, j'envoie la victoire a l'adversaire */
            if (tous_bateaux_coules(grille_bateaux))
            {
                envoyer_message(sock, msg_victoire_adverse);
                printf("Tous vos bateaux sont coules. Victoire de l'adversaire !\n");
                break;
            }
        }
        else
        {
            fprintf(stderr, "Message serveur inattendu : '%s'\n", buf);
            break;
        }
    }

    /* 6. Fermeture propre de la socket */
    close(sock);
    return EXIT_SUCCESS;
}