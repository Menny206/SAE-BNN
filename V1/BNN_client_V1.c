#include <arpa/inet.h>   /* inet_pton(), htons() : conversion d'adresses IP et ports */
#include <netinet/in.h>  /* struct sockaddr_in, AF_INET */
#include <stdio.h>       /* printf(), fprintf(), fgets(), snprintf(), sscanf() */
#include <stdlib.h>      /* atoi(), srand(), EXIT_SUCCESS, EXIT_FAILURE */
#include <string.h>      /* memset(), strlen(), strcmp(), strchr(), strcspn() */
#include <sys/socket.h>  /* socket(), connect(), send(), recv() */
#include <unistd.h>      /* close(), getpid() */
#include <time.h>        /* time() */

#include "jeu_V1.h"    /* Fonctions et constantes métier de la bataille navale (V1) */

#define TAILLE_BUF 256   /* Taille maximale des buffers de lecture/ecriture/saisie */

/*
 * Lit un message texte termine par le caractere nul '\0' depuis la socket TCP.
 * Pourquoi octet par octet ? TCP est un flux continu (stream) : un seul recv()
 * peut lire un morceau de message ou plusieurs messages colles. Lire jusqu'a '\0'
 * garantit de recuperer un message complet a la fois.
 * Retour : 0 si ok, -1 si erreur ou deconnexion (recv <= 0).
 */
static int lire_message(int sock, char *buf, size_t taille_buf)
{
    size_t pos = 0;

    /* On garde toujours 1 place libre (pos + 1 < taille_buf) pour placer '\0' */
    while (pos + 1 < taille_buf)
    {
        char c;
        ssize_t n = recv(sock, &c, 1, 0); /* Lit 1 octet bloquant sur la socket */
        if (n <= 0)
        {
            /* n == 0 : fermeture propre par le pair ; n < 0 : erreur reseau */
            return -1;
        }
        buf[pos++] = c;
        if (c == '\0')
        {
            /* Fin du message protocole atteinte */
            return 0;
        }
    }

    /* Securite : force la fin de chaine si le buffer est plein avant '\0' */
    buf[taille_buf - 1] = '\0';
    return 0;
}

/*
 * Envoie integralement une chaine de caracteres terminée par '\0' sur la socket.
 * Pourquoi une boucle while ? send() peut n'envoyer qu'une partie des octets
 * demandés en un seul appel ; il faut donc continuer jusqu'a tout envoyer.
 * Retour : 0 si tout est envoye, -1 en cas d'erreur.
 */
static int envoyer_message(int sock, const char *msg)
{
    size_t len = strlen(msg) + 1; /* +1 pour inclure le '\0' de fin de message */
    size_t total = 0;             /* Nombre d'octets deja envoyes */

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

/*
 * Vide le reste de la ligne courante sur l'entree standard (stdin).
 * Utile quand l'utilisateur tape plus de caracteres que la taille du buffer
 * (par ex. une longue ligne sans '\n' lu par fgets), afin que les restes
 * ne polluent pas la saisie suivante.
 */
static void vider_stdin(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
        /* Consomme les caracteres excedentaires jusqu'au saut de ligne ou EOF */
    }
}

/*
 * Demande a l'utilisateur de saisir un numero de case valide et non encore joue.
 * Valide :
 *  1) le format (via verifier_format_case),
 *  2) l'intervalle [1 .. NB_CASES],
 *  3) la disponibilite sur grille_tirs (via case_disponible).
 * Retour : numero de case choisi (>= 1), ou -1 en cas d'erreur/EOF sur stdin.
 */
static int choisir_case_valide(char grille_tirs[TAILLE][TAILLE])
{
    char saisie[TAILLE_BUF];

    while (1)
    {
        printf("\nChoisissez une case (1 a %d) : ", NB_CASES);
        fflush(stdout); /* Force l'affichage immediat avant une lecture bloquante */

        if (fgets(saisie, sizeof(saisie), stdin) == NULL)
        {
            return -1;
        }

        /* Si '\n' n'est pas present, la ligne etait plus longue que saisie */
        if (strchr(saisie, '\n') == NULL)
        {
            vider_stdin();
        }
        else
        {
            /* Supprime le '\n' final pour nettoyer la chaine saisie */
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

/* Convertit un caractere de resultat ('T' / autre) en mot du protocole ("touche"/"rate") */
static const char *resultat_vers_mot(char res)
{
    return (res == TOUCHE) ? "touche" : "rate";
}

/* Convertit un mot du protocole ("touche" / autre) en caractere interne de grille */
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
    /* Verification des arguments en ligne de commande : <ip_serveur> <port> */
    if (argc != 3)
    {
        fprintf(stderr, "USAGE : %s <ip_serveur> <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *ip_serveur = argv[1];
    int port = atoi(argv[2]); /* Conversion ASCII -> entier (port TCP) */

    /* =====================================================================
     * 1. Creation de la socket TCP et connexion au serveur (Joueur 2)
     * ===================================================================== */
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror("Erreur en creation de la socket");
        return EXIT_FAILURE;
    }
    printf("Socket creee! (%d)\n", sock);

    /* Preparation de l'adresse du serveur distant */
    struct sockaddr_in addr_serveur;
    memset(&addr_serveur, 0, sizeof(addr_serveur)); /* Mise a zero de la structure */
    addr_serveur.sin_family = AF_INET;               /* Famille d'adresses IPv4 */
    addr_serveur.sin_port = htons((uint16_t)port);   /* Port en ordre reseau (big-endian) */

    /* Conversion de l'adresse IP texte (ex: "127.0.0.1") en adresse binaire reseau */
    if (inet_pton(AF_INET, ip_serveur, &addr_serveur.sin_addr) <= 0)
    {
        fprintf(stderr, "Adresse IP invalide : %s\n", ip_serveur);
        close(sock);
        return EXIT_FAILURE;
    }

    /* Etablit la connexion TCP vers le serveur */
    if (connect(sock, (struct sockaddr *)&addr_serveur, sizeof(addr_serveur)) < 0)
    {
        perror("Erreur de connexion avec le serveur distant");
        close(sock);
        return EXIT_FAILURE;
    }
    printf("Connexion au serveur %s:%d reussie!\n", ip_serveur, port);

    /* =====================================================================
     * 2. Handshake initial : attente et verification du message "start"
     * ===================================================================== */
    char buf[TAILLE_BUF];
    if (lire_message(sock, buf, sizeof(buf)) < 0)
    {
        fprintf(stderr, "Erreur de reception du message 'start'\n");
        close(sock);
        return EXIT_FAILURE;
    }

    if (strcmp(buf, "start") != 0)
    {
        fprintf(stderr, "Message inattendu : '%s'\n", buf);
        close(sock);
        return EXIT_FAILURE;
    }

    printf("Message recu : %s\n", buf);
    printf("===== BATAILLE NAVALE V1 =====\n");

    /* =====================================================================
     * 3. Initialisation locale des grilles et placement des bateaux
     * ===================================================================== */
    char grille_bateaux[TAILLE][TAILLE]; /* Mes bateaux et les tirs recus */
    char grille_tirs[TAILLE][TAILLE];    /* Mes tirs sur l'adversaire */

    initialiser_grille(grille_bateaux);
    initialiser_grille(grille_tirs);

    /* Graine aleatoire combinant l'heure et le PID pour eviter deux tirages identiques */
    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());

    placer_bateaux(grille_bateaux);
    afficher_grilles(grille_bateaux, grille_tirs);

    /* En V1, le client (Joueur 1) commence : au 1er tour il envoie juste "<case>",
       aux tours suivants il envoie "continue <case> <touche|rate sur mon bateau>" */
    int premier_tour = 1;
    char resultat_tir_adverse = RATE;

    /* =====================================================================
     * 4. Boucle principale de jeu (tour par tour)
     * ===================================================================== */
    while (1)
    {
        /* Choix et memorisation de ma case d'attaque pour ce tour */
        int ma_case = choisir_case_valide(grille_tirs);
        if (ma_case < 0)
        {
            fprintf(stderr, "Erreur lors de la saisie de la case.\n");
            break;
        }

        memoriser_tir(grille_tirs, ma_case);

        /* Construction du message a envoyer au serveur */
        char msg_envoi[TAILLE_BUF];
        if (premier_tour)
        {
            snprintf(msg_envoi, sizeof(msg_envoi), "%d", ma_case);
            premier_tour = 0;
        }
        else
        {
            /* Indique ma nouvelle case + le resultat du tir precedent du serveur sur moi */
            snprintf(msg_envoi, sizeof(msg_envoi), "continue %d %s",
                     ma_case, resultat_vers_mot(resultat_tir_adverse));
        }

        if (envoyer_message(sock, msg_envoi) < 0)
        {
            fprintf(stderr, "Erreur d'envoi du tir\n");
            break;
        }
        printf("Message envoye : %s\n", msg_envoi);

        /* =================================================================
         * 5. Reception et traitement de la reponse du serveur
         * ================================================================= */
        if (lire_message(sock, buf, sizeof(buf)) < 0)
        {
            fprintf(stderr, "Erreur de reception de la reponse serveur\n");
            break;
        }
        printf("Message recu : %s\n", buf);

        /* Cas 1 : le serveur signale que notre dernier tir a coule tous ses bateaux */
        if (strcmp(buf, "1wins") == 0)
        {
            maj_grille_tirs(grille_tirs, ma_case, TOUCHE);
            afficher_grilles(grille_bateaux, grille_tirs);
            printf("Victoire du Joueur 1 (Client) !\n");
            break;
        }

        /* Cas 2 : le serveur repond "continue <case_adverse> <touche|rate>"
           (<touche|rate> est le resultat de NOTRE tir ma_case sur le serveur) */
        int case_adverse = 0;
        char mot_mon_tir[32] = {0};
        if (sscanf(buf, "continue %d %31s", &case_adverse, mot_mon_tir) == 2)
        {
            /* Met a jour ma grille de tirs avec le verdict du serveur sur ma_case */
            char res_mon_tir = mot_vers_resultat(mot_mon_tir);
            maj_grille_tirs(grille_tirs, ma_case, res_mon_tir);

            /* Evalue le tir du serveur (case_adverse) sur MA grille de bateaux */
            resultat_tir_adverse = recevoir_tir(grille_bateaux, case_adverse);
            printf("Tir du serveur en %d -> %s\n",
                   case_adverse, resultat_vers_mot(resultat_tir_adverse));

            afficher_grilles(grille_bateaux, grille_tirs);

            /* Si tous mes bateaux sont coules, j'annonce "2wins" au serveur */
            if (tous_bateaux_coules(grille_bateaux))
            {
                if (envoyer_message(sock, "2wins") < 0)
                {
                    fprintf(stderr, "Erreur lors de l'envoi de '2wins'\n");
                }
                printf("Tous vos bateaux sont coules. Victoire du Joueur 2 (Serveur) !\n");
                break;
            }
        }
        else
        {
            /* Tout autre message est considere comme hors protocole */
            fprintf(stderr, "Message serveur invalide ou inattendu : '%s'\n", buf);
            break;
        }
    }

    /* =====================================================================
     * 6. Liberation des ressources reseau
     * ===================================================================== */
    close(sock);
    return EXIT_SUCCESS;
}