/* =========================================================================
 * FICHIER : BNN_client_V3.c
 * ROLE    : Client de la Bataille Navale en Reseau (Version 3)
 *           Gere dynamiquement 3 roles attribues par le serveur :
 *             - "start 1"   -> Joueur 1 (commence la partie)
 *             - "start 2"   -> Joueur 2 (attend le 1er tir de J1)
 *             - "spectator" -> Spectateur (observe la partie sans jouer)
 * ========================================================================= */

#include <arpa/inet.h>  /* Pour inet_pton() et htons() */
#include <netinet/in.h> /* Pour la structure sockaddr_in */
#include <stdio.h>      /* Pour printf(), fprintf(), fgets(), snprintf() */
#include <stdlib.h>     /* Pour atoi(), srand(), EXIT_SUCCESS, EXIT_FAILURE */
#include <string.h>     /* Pour memset(), strlen(), strcmp(), strchr(), strcspn() */
#include <sys/socket.h> /* Pour socket(), connect(), send(), recv() */
#include <unistd.h>     /* Pour close() et getpid() */
#include <time.h>       /* Pour time() (initialisation de l'aleatoire) */

// [V2] Ancien header de la version 2 :
// #include "jeu_V2.h"
// [V3] Inclusion des fonctions communes de jeu (grilles, bateaux, verification) :
#include "jeu_V3.h"

#define TAILLE_BUF 256 /* Taille maximale d'un message echange sur le reseau */

/* -------------------------------------------------------------------------
 * FONCTION : lire_message
 * ROLE     : Lit un message complet sur la socket TCP jusqu'au caractere '\n'
 *            (ou '\0'). Permet de dialoguer avec le serveur V3 d'Aysu
 *            tout en evitant les bugs de fragmentation TCP.
 * RETOUR   : 0 si succes, -1 si erreur ou deconnexion du serveur.
 * ------------------------------------------------------------------------- */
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

        // [V2] Ancien marqueur de fin de message :
        // if (c == '\0')
        // [V3] Le serveur V3 termine ses lignes par '\n' (on garde '\0' par securite) :
        if (c == '\n' || c == '\0')
        {
            buf[pos] = '\0';
            return 0;
        }

        buf[pos++] = c;
    }

    buf[taille_buf - 1] = '\0';
    return 0;
}

/* -------------------------------------------------------------------------
 * FONCTION : envoyer_message
 * ROLE     : Envoie l'integralite d'une chaine suivie de '\n' sur la socket TCP.
 * RETOUR   : 0 si tout a ete envoye, -1 en cas d'erreur.
 * ------------------------------------------------------------------------- */
static int envoyer_message(int sock, const char *msg)
{
    // [V2] Ancien envoi avec '\0' :
    // size_t len = strlen(msg) + 1;
    // [V3] Envoi compatible avec recv_line() du serveur V3 (termine par '\n') :
    char ligne[TAILLE_BUF];
    int nb = snprintf(ligne, sizeof(ligne), "%s\n", msg);
    if (nb < 0 || (size_t)nb >= sizeof(ligne))
    {
        return -1;
    }

    size_t len = (size_t)nb;
    size_t total = 0;

    while (total < len)
    {
        ssize_t n = send(sock, ligne + total, len - total, 0);
        if (n <= 0)
        {
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

/* -------------------------------------------------------------------------
 * FONCTION : vider_stdin
 * ROLE     : Vide le tampon d'entree clavier (stdin) si l'utilisateur a tape
 *            trop de caracteres, afin de ne pas perturber la saisie suivante.
 * ------------------------------------------------------------------------- */
static void vider_stdin(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
    {
        /* Lecture et suppression des caracteres restants jusqu'a Entree */
    }
}

/* -------------------------------------------------------------------------
 * FONCTION : choisir_case_valide
 * ROLE     : Demande au joueur de saisir un numero de case entre 1 et 100
 *            et boucle tant que le format est invalide ou que la case
 *            a deja ete ciblee.
 * RETOUR   : Le numero de case valide (1..100), ou -1 en cas d'erreur EOF.
 * ------------------------------------------------------------------------- */
static int choisir_case_valide(char grille_tirs[TAILLE][TAILLE])
{
    char saisie[TAILLE_BUF];

    while (1)
    {
        printf("\nChoisissez une case (1 a %d) : ", NB_CASES);
        fflush(stdout); /* Force l'affichage immediat du texte avant la saisie */

        /* Lecture securisee de la ligne tapee au clavier */
        if (fgets(saisie, sizeof(saisie), stdin) == NULL)
        {
            return -1; /* Fin de fichier (Ctrl+D) ou erreur de lecture */
        }

        /* Si '\n' n'est pas dans saisie, l'utilisateur a depasse TAILLE_BUF */
        if (strchr(saisie, '\n') == NULL)
        {
            vider_stdin();
        }
        else
        {
            /* Remplace le retour a la ligne '\n' par la fin de chaine '\0' */
            saisie[strcspn(saisie, "\n")] = '\0';
        }

        /* Verification que la saisie est bien un entier compris entre 1 et 100 */
        int num = verifier_format_case(saisie);
        if (num < 1 || num > NB_CASES)
        {
            printf("Case invalide ! Choisissez un numero entre 1 et %d.\n", NB_CASES);
            continue;
        }

        /* Verification que cette case n'a pas deja ete tiree precedemment */
        if (!case_disponible(grille_tirs, num))
        {
            printf("Cette case a deja ete jouee !\n");
            continue;
        }

        return num; /* La case est valide et disponible */
    }
}

/* -------------------------------------------------------------------------
 * FONCTION : resultat_vers_mot
 * ROLE     : Convertit le caractere interne ('T' ou 'O') en mot protocole
 *            ("touche" ou "rate") pour l'envoi sur le reseau.
 * ------------------------------------------------------------------------- */
static const char *resultat_vers_mot(char res)
{
    return (res == TOUCHE) ? "touche" : "rate";
}

/* -------------------------------------------------------------------------
 * FONCTION : mot_vers_resultat
 * ROLE     : Convertit le mot recu du reseau ("touche" ou "rate") en symbole
 *            de grille ('T' ou 'O').
 * ------------------------------------------------------------------------- */
static char mot_vers_resultat(const char *mot)
{
    if (strcmp(mot, "touche") == 0)
    {
        return TOUCHE;
    }
    return RATE;
}

/* =========================================================================
 * FONCTION PRINCIPALE : main
 * ========================================================================= */
int main(int argc, char *argv[])
{
    /* Verification des arguments passes en ligne de commande */
    if (argc != 3)
    {
        fprintf(stderr, "USAGE : %s <ip_serveur> <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *ip_serveur = argv[1]; /* Adresse IPv4 du serveur (ex: 127.0.0.1) */
    int port = atoi(argv[2]);         /* Conversion du port texte en entier (ex: 5000) */

    /* ---------------------------------------------------------------------
     * ETAPE 1 : Creation de la socket client et connexion TCP au serveur
     * --------------------------------------------------------------------- */
    int sock = socket(AF_INET, SOCK_STREAM, 0); /* AF_INET = IPv4, SOCK_STREAM = TCP */
    if (sock < 0)
    {
        perror("Erreur en creation de la socket");
        return EXIT_FAILURE;
    }
    printf("Socket creee! (%d)\n", sock);

    /* Preparation de la structure d'adresse du serveur distant */
    struct sockaddr_in addr_serveur;
    memset(&addr_serveur, 0, sizeof(addr_serveur));   /* Mise a zero de la structure */
    addr_serveur.sin_family = AF_INET;                /* Famille d'adresses IPv4 */
    addr_serveur.sin_port = htons((uint16_t)port);    /* Conversion du port en format reseau (Big-Endian) */

    /* Conversion de l'adresse IP texte (ex: "127.0.0.1") en format binaire reseau */
    if (inet_pton(AF_INET, ip_serveur, &addr_serveur.sin_addr) <= 0)
    {
        fprintf(stderr, "Adresse IP invalide : %s\n", ip_serveur);
        close(sock);
        return EXIT_FAILURE;
    }

    /* Demande de connexion TCP vers le serveur */
    if (connect(sock, (struct sockaddr *)&addr_serveur, sizeof(addr_serveur)) < 0)
    {
        perror("Erreur de connexion avec le serveur distant");
        close(sock);
        return EXIT_FAILURE;
    }
    printf("Connexion au serveur %s:%d reussie!\n", ip_serveur, port);

    /* ---------------------------------------------------------------------
     * ETAPE 2 : Reception du role attribue par le serveur
     *           ("start 1", "start 2" ou "spectator")
     * --------------------------------------------------------------------- */
    char buf[TAILLE_BUF];
    if (lire_message(sock, buf, sizeof(buf)) < 0)
    {
        fprintf(stderr, "Erreur de reception du message de demarrage\n");
        close(sock);
        return EXIT_FAILURE;
    }

    // [V2] Ancienne verification V2 (uniquement Joueur 1 et Joueur 2) :
    // int numero_joueur = 0;
    // if (strcmp(buf, "start 1") == 0)
    // {
    //     numero_joueur = 1;
    // }
    // else if (strcmp(buf, "start 2") == 0)
    // {
    //     numero_joueur = 2;
    // }
    // else
    // {
    //     fprintf(stderr, "Message de demarrage inattendu : '%s'\n", buf);
    //     close(sock);
    //     return EXIT_FAILURE;
    // }

    // [V3] Verification du role : Joueur 1, Joueur 2 ou Spectateur
    int numero_joueur = 0;
    if (strcmp(buf, "start 1") == 0)
    {
        numero_joueur = 1; /* Ce client est le premier joueur */
    }
    else if (strcmp(buf, "start 2") == 0)
    {
        numero_joueur = 2; /* Ce client est le deuxieme joueur */
    }
    else if (strcmp(buf, "spectator") == 0)
    {
        /* Mode Spectateur : le client n'a pas de grille et ne joue pas */
        printf("Message recu : %s -> Vous etes SPECTATEUR !\n", buf);
        printf("===== BATAILLE NAVALE V3 (SPECTATEUR) =====\n");

        /* Boucle infinie de lecture seule jusqu'a la fin de la partie */
        while (1)
        {
            /* Attente d'un message d'observation relaye par le serveur */
            if (lire_message(sock, buf, sizeof(buf)) < 0)
            {
                printf("Fin de connexion avec le serveur.\n");
                break;
            }

            /* Detection de la victoire du Joueur 1 */
            if (strcmp(buf, "1wins") == 0 || strcmp(buf, "obs J1 1wins") == 0 || strcmp(buf, "obs J2 1wins") == 0)
            {
                printf(">>> FIN DE PARTIE : VICTOIRE DU JOUEUR 1 ! <<<\n");
                break;
            }

            /* Detection de la victoire du Joueur 2 */
            if (strcmp(buf, "2wins") == 0 || strcmp(buf, "obs J1 2wins") == 0 || strcmp(buf, "obs J2 2wins") == 0)
            {
                printf(">>> FIN DE PARTIE : VICTOIRE DU JOUEUR 2 ! <<<\n");
                break;
            }

            /* Affichage brut du coup joue (ex: "obs J1 42" ou "obs J2 continue 15 touche") */
            printf("[SPECTATEUR] %s\n", buf);
        }

        /* Fermeture propre de la socket spectateur et arret du programme */
        close(sock);
        return EXIT_SUCCESS;
    }
    else
    {
        /* Message non reconnu */
        fprintf(stderr, "Message de demarrage inattendu : '%s'\n", buf);
        close(sock);
        return EXIT_FAILURE;
    }

    /* Definition dynamique des messages de victoire selon le numero du joueur */
    const char *msg_ma_victoire = (numero_joueur == 1) ? "1wins" : "2wins";
    const char *msg_victoire_adverse = (numero_joueur == 1) ? "2wins" : "1wins";

    printf("Message recu : %s -> Vous incarnez le JOUEUR %d !\n", buf, numero_joueur);
    // [V2] printf("===== BATAILLE NAVALE V2 (JOUEUR %d) =====\n", numero_joueur);
    printf("===== BATAILLE NAVALE V3 (JOUEUR %d) =====\n", numero_joueur);

    /* ---------------------------------------------------------------------
     * ETAPE 3 : Initialisation des grilles et placement aleatoire des bateaux
     * --------------------------------------------------------------------- */
    char grille_bateaux[TAILLE][TAILLE]; /* Grille contenant nos propres bateaux */
    char grille_tirs[TAILLE][TAILLE];    /* Grille memorisant nos tirs sur l'adversaire */

    initialiser_grille(grille_bateaux); /* Remplit la grille de '.' */
    initialiser_grille(grille_tirs);    /* Remplit la grille de '.' */

    /* Graine aleatoire combinee avec getpid() pour que J1 et J2 aient des grilles differentes */
    srand((unsigned int)time(NULL) ^ (unsigned int)getpid());

    placer_bateaux(grille_bateaux);               /* Place les 5 navires (17 cases 'B') */
    afficher_grilles(grille_bateaux, grille_tirs); /* Affiche les deux grilles cote a cote */

    int premier_tour = 1;            /* Indique s'il s'agit du tout premier envoi de J1 */
    char resultat_tir_adverse = RATE; /* Memorise le resultat du dernier tir subi */

    /* Si je suis le Joueur 2, j'attends le premier tir du Joueur 1 avant d'entrer dans la boucle */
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

        /* Au tour 1, J1 envoie uniquement le numero de case (ex: "42") */
        int case_j1 = verifier_format_case(buf);
        if (case_j1 < 1 || case_j1 > NB_CASES)
        {
            fprintf(stderr, "Premier tir de J1 invalide : '%s'\n", buf);
            close(sock);
            return EXIT_FAILURE;
        }

        /* Applique le tir de J1 sur notre grille de bateaux ('T' si touche, 'O' si rate) */
        resultat_tir_adverse = recevoir_tir(grille_bateaux, case_j1);
        printf("Tir du Joueur 1 en %d -> %s\n",
               case_j1, resultat_vers_mot(resultat_tir_adverse));

        afficher_grilles(grille_bateaux, grille_tirs);

        /* Le tout premier envoi de J2 utilisera deja le format "continue <case> <resultat>" */
        premier_tour = 0;
    }

    /* ---------------------------------------------------------------------
     * ETAPE 4 : Boucle principale de jeu (tour par tour)
     * --------------------------------------------------------------------- */
    while (1)
    {
        /* 4a. Saisie et validation de la case ciblee par le joueur */
        int ma_case = choisir_case_valide(grille_tirs);
        if (ma_case < 0)
        {
            fprintf(stderr, "Erreur lors de la saisie de la case.\n");
            break;
        }

        /* Marque provisoirement la case comme jouee sur notre grille de tirs */
        memoriser_tir(grille_tirs, ma_case);

        /* 4b. Construction du message protocole a envoyer */
        char msg_envoi[TAILLE_BUF];
        if (premier_tour)
        {
            /* Premier coup de J1 : envoi simple du numero de case (ex: "42") */
            snprintf(msg_envoi, sizeof(msg_envoi), "%d", ma_case);
            premier_tour = 0;
        }
        else
        {
            /* Coups suivants : envoi de notre case + resultat du tir adverse precedent */
            snprintf(msg_envoi, sizeof(msg_envoi), "continue %d %s",
                     ma_case, resultat_vers_mot(resultat_tir_adverse));
        }

        /* Envoi du message au serveur (qui le relayera a l'adversaire et aux spectateurs) */
        if (envoyer_message(sock, msg_envoi) < 0)
        {
            fprintf(stderr, "Erreur d'envoi du tir\n");
            break;
        }
        printf("Message envoye : %s\n", msg_envoi);

        /* -----------------------------------------------------------------
         * ETAPE 5 : Reception et traitement de la reponse de l'adversaire
         * ----------------------------------------------------------------- */
        printf("\nEn attente du coup de l'adversaire...\n");
        if (lire_message(sock, buf, sizeof(buf)) < 0)
        {
            fprintf(stderr, "Erreur de reception de la reponse serveur\n");
            break;
        }
        printf("Message recu : %s\n", buf);

        /* Cas 1 : L'adversaire annonce que j'ai coule son dernier bateau ("1wins" ou "2wins") */
        if (strcmp(buf, msg_ma_victoire) == 0)
        {
            maj_grille_tirs(grille_tirs, ma_case, TOUCHE); /* Met a jour notre dernier tir en 'T' */
            afficher_grilles(grille_bateaux, grille_tirs);
            printf(">>> VICTOIRE DU JOUEUR %d (VOUS) ! <<<\n", numero_joueur);
            break; /* Sortie de la boucle de jeu */
        }

        /* Cas 2 : La partie continue -> format attendu : "continue <case_adverse> <touche|rate>" */
        int case_adverse = 0;
        char mot_mon_tir[32] = {0};
        if (sscanf(buf, "continue %d %31s", &case_adverse, mot_mon_tir) == 2)
        {
            /* Met a jour notre grille de tirs avec le resultat de notre tir precedent */
            char res_mon_tir = mot_vers_resultat(mot_mon_tir);
            maj_grille_tirs(grille_tirs, ma_case, res_mon_tir);

            /* Applique le nouveau tir de l'adversaire sur notre propre grille de bateaux */
            resultat_tir_adverse = recevoir_tir(grille_bateaux, case_adverse);
            printf("Tir de l'adversaire en %d -> %s\n",
                   case_adverse, resultat_vers_mot(resultat_tir_adverse));

            /* Reaffiche les deux grilles actualisees */
            afficher_grilles(grille_bateaux, grille_tirs);

            /* Verifie si l'adversaire vient de couler notre dernier bateau */
            if (tous_bateaux_coules(grille_bateaux))
            {
                /* Envoie le signal de victoire de l'adversaire ("2wins" pour J1, "1wins" pour J2) */
                if (envoyer_message(sock, msg_victoire_adverse) < 0)
                {
                    fprintf(stderr, "Erreur lors de l'envoi de '%s'\n", msg_victoire_adverse);
                }
                printf("Tous vos bateaux sont coules. Victoire de l'adversaire (%s) !\n", msg_victoire_adverse);
                break; /* Sortie de la boucle de jeu */
            }
        }
        else
        {
            /* Message recu non conforme au protocole */
            fprintf(stderr, "Message serveur invalide ou inattendu : '%s'\n", buf);
            break;
        }
    }

    /* ---------------------------------------------------------------------
     * ETAPE 6 : Fermeture propre de la socket avant de quitter le programme
     * --------------------------------------------------------------------- */
    close(sock);
    return EXIT_SUCCESS;
}