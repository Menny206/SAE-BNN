#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <time.h>

// [V1] Ancien header V1 :
// #include "jeu_V1.h"
// [V2] Header V2 (copié depuis jeu_V1.h, à synchroniser avec le travail d'Aysu) :
#include "jeu_V2.h"

#define TAILLE_BUF 256

static int lire_message(int sock, char *buf, size_t taille_buf)
{
    size_t pos = 0;
    while (pos + 1 < taille_buf)
    {
        char c;
        ssize_t n = recv(sock, &c, 1, 0);
        if (n <= 0)
        {
            return -1;
        }
        buf[pos++] = c;
        if (c == '\0')
        {
            return 0;
        }
    }
    buf[taille_buf - 1] = '\0';
    return 0;
}

static int envoyer_message(int sock, const char *msg)
{
    size_t len = strlen(msg) + 1; /* Inclut le caractere '\0' */
    size_t total = 0;
    while (total < len)
    {
        ssize_t n = send(sock, msg + total, len - total, 0);
        if (n <= 0)
        {
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

static void vider_stdin(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
    }
}

static int choisir_case_valide(char grille_tirs[TAILLE][TAILLE])
{
    char saisie[TAILLE_BUF];

    while (1)
    {
        printf("\nChoisissez une case (1 a %d) : ", NB_CASES);
        fflush(stdout);

        if (fgets(saisie, sizeof(saisie), stdin) == NULL)
        {
            return -1;
        }

        if (strchr(saisie, '\n') == NULL)
        {
            vider_stdin();
        }
        else
        {
            saisie[strcspn(saisie, "\n")] = '\0';
        }

        int num = verifier_format_case(saisie);
        if (num < 1 || num > NB_CASES)
        {
            printf("Case invalide ! Choisissez un numero entre 1 et %d.\n", NB_CASES);
            continue;
        }

        if (!case_disponible(grille_tirs, num))
        {
            printf("Cette case a deja ete jouee !\n");
            continue;
        }

        return num;
    }
}

static const char *resultat_vers_mot(char res)
{
    return (res == TOUCHE) ? "touche" : "rate";
}

static char mot_vers_resultat(const char *mot)
{
    if (strcmp(mot, "touche") == 0)
    {
        return TOUCHE;
    }
    return RATE;
}

int main(int argc, char *argv[])
{
    if (argc != 3)
    {
        fprintf(stderr, "USAGE : %s <ip_serveur> <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *ip_serveur = argv[1];
    int port = atoi(argv[2]);

    /* 1. Creation de la socket et connexion TCP */
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror("Erreur en creation de la socket");
        return EXIT_FAILURE;
    }
    printf("Socket creee! (%d)\n", sock);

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
        perror("Erreur de connexion avec le serveur distant");
        close(sock);
        return EXIT_FAILURE;
    }
    printf("Connexion au serveur %s:%d reussie!\n", ip_serveur, port);

    /* 2. Reception du message "start 1" ou "start 2" */
    char buf[TAILLE_BUF];
    if (lire_message(sock, buf, sizeof(buf)) < 0)
    {
        fprintf(stderr, "Erreur de reception du message 'start'\n");
        close(sock);
        return EXIT_FAILURE;
    }

    // [V1] Ancienne verification stricte sur "start" :
    // if (strcmp(buf, "start") != 0)
    // {
    // fprintf(stderr, "Message inattendu : '%s'\n", buf);
    // close(sock);
    // return EXIT_FAILURE;
    // }
    // printf("Message recu : %s\n", buf);
    // printf("===== BATAILLE NAVALE V1 =====\n");

    // [V2] Verification du role atribue par le serveur ("start 1" ou "start 2") :
    int numero_joueur = 0;
    if (strcmp(buf, "start 1") == 0)
    {
        numero_joueur = 1;
    }
    else if (strcmp(buf, "start 2") == 0)
    {
        numero_joueur = 2;
    }
    else
    {
        fprintf(stderr, "Message de demarrage inattendu : '%s'\n", buf);
        close(sock);
        return EXIT_FAILURE;
    }

    const char *msg_ma_victoire = (numero_joueur == 1) ? "1wins" : "2wins";
    const char *msg_victoire_adverse = (numero_joueur == 1) ? "2wins" : "1wins";

    printf("Message recu : %s -> Vous incarnez le JOUEUR %d !\n", buf, numero_joueur);
    printf("===== BATAILLE NAVALE V2 (JOUEUR %d) =====\n", numero_joueur);

    /* 3. Initialiser les deux grilles, placer les bateaux et afficher */
    char grille_bateaux[TAILLE][TAILLE];
    char grille_tirs[TAILLE][TAILLE];

    initialiser_grille(grille_bateaux);
    initialiser_grille(grille_tirs);

    // Initialisation du generateur aleatoire (PID different pour J1 et J2)
    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());

    placer_bateaux(grille_bateaux);
    afficher_grilles(grille_bateaux, grille_tirs);

    int premier_tour = 1;
    char resultat_tir_adverse = RATE;

    // [V2] Si je suis le Joueur 2, j'attends le tout premier tir du Joueur 1 avant de jouer :
    if (numero_joueur == 2)
    {
        printf("\nEn attente du premier tir du Joueur 1...\n");
        if (lire_message(sock, buf, sizeof(buf)) < 0)
        {
            fprintf(stderr, "Erreur de reception du premier tir de J1\n");
            close(sock);
            return EXIT_FAILURE;
        }
        printf("Message recu : %s\n", buf);

        int case_j1 = verifier_format_case(buf);
        if (case_j1 < 1 || case_j1 > NB_CASES)
        {
            fprintf(stderr, "Premier tir de J1 invalide : '%s'\n", buf);
            close(sock);
            return EXIT_FAILURE;
        }

        resultat_tir_adverse = recevoir_tir(grille_bateaux, case_j1);
        printf("Tir du Joueur 1 en %d -> %s\n",
            case_j1, resultat_vers_mot(resultat_tir_adverse));

        afficher_grilles(grille_bateaux, grille_tirs);

        /* Pour J2, son premier envoi contiendra deja "continue <case_J2> <res_tir_J1>" */
        premier_tour = 0;
    }

    /* 4. Boucle de jeu */
    while (1)
    {
        int ma_case = choisir_case_valide(grille_tirs);
        if (ma_case < 0)
        {
            fprintf(stderr, "Erreur lors de la saisie de la case.\n");
            break;
        }

        memoriser_tir(grille_tirs, ma_case);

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
        {
            fprintf(stderr, "Erreur d'envoi du tir\n");
            break;
        }
        printf("Message envoye : %s\n", msg_envoi);

        /* 5. Reception de la reponse du serveur (relayee depuis l'adversaire) */
        printf("\nEn attente du coup de l'adversaire...\n");
        if (lire_message(sock, buf, sizeof(buf)) < 0)
        {
            fprintf(stderr, "Erreur de reception de la reponse serveur\n");
            break;
        }
        printf("Message recu : %s\n", buf);

        // [V1] Ancienne verification fixe sur "1wins" :
        // if (strcmp(buf, "1wins") == 0)
        // {
        // maj_grille_tirs(grille_tirs, ma_case, TOUCHE);
        // afficher_grilles(grille_bateaux, grille_tirs);
        // printf("Victoire du Joueur 1 (Client) !\n");
        // break;
        // }

        // [V2] Verification dynamique de ma victoire ("1wins" pour J1, "2wins" pour J2) :
        if (strcmp(buf, msg_ma_victoire) == 0)
        {
            maj_grille_tirs(grille_tirs, ma_case, TOUCHE);
            afficher_grilles(grille_bateaux, grille_tirs);
            printf(">>> VICTOIRE DU JOUEUR %d (VOUS) ! <<<\n", numero_joueur);
            break;
        }

        int case_adverse = 0;
        char mot_mon_tir[32] = {0};
        if (sscanf(buf, "continue %d %31s", &case_adverse, mot_mon_tir) == 2)
        {
            char res_mon_tir = mot_vers_resultat(mot_mon_tir);
            maj_grille_tirs(grille_tirs, ma_case, res_mon_tir);

            resultat_tir_adverse = recevoir_tir(grille_bateaux, case_adverse);
            printf("Tir de l'adversaire en %d -> %s\n",
                case_adverse, resultat_vers_mot(resultat_tir_adverse));

            afficher_grilles(grille_bateaux, grille_tirs);

            if (tous_bateaux_coules(grille_bateaux))
            {
                // [V1] Ancien envoi fixe de "2wins" :
                // if (envoyer_message(sock, "2wins") < 0)
                // {
                // fprintf(stderr, "Erreur lors de l'envoi de '2wins'\n");
                // }
                // printf("Tous vos bateaux sont coules. Victoire du Joueur 2 (Serveur) !\n");

                // [V2] Envoi dynamique de la victoire adverse ("2wins" si je suis J1, "1wins" si je suis J2) :
                if (envoyer_message(sock, msg_victoire_adverse) < 0)
                {
                    fprintf(stderr, "Erreur lors de l'envoi de '%s'\n", msg_victoire_adverse);
                }
                printf("Tous vos bateaux sont coules. Victoire de l'adversaire (%s) !\n", msg_victoire_adverse);
                break;
            }
        }
        else
        {
            fprintf(stderr, "Message serveur invalide ou inattendu : '%s'\n", buf);
            break;
        }
    }

    /* 6. Fermeture de la socket */
    close(sock);
    return EXIT_SUCCESS;
}