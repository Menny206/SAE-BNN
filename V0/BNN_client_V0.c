#include <stdio.h>
#include <stdlib.h> /* pour exit */
#include <unistd.h> /* pour read, write, close, sleep */
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>     /* pour memset */
#include <netinet/in.h> /* pour struct sockaddr_in */
#include <arpa/inet.h>  /* pour htons et inet_aton */
#include <arpa/inet.h>  /* pour htons et inet_aton */

#include <ctype.h>

#define TAILLE 10

// FONCTIONS DE GESTION DE LA GRILLE - Alexandra

// Initialiser la grille
void initialiser_grille(char grille[TAILLE][TAILLE])
{
    for (int i = 0; i < TAILLE; i++)
    {
        for (int j = 0; j < TAILLE; j++)
        {
            grille[i][j] = '.';
        }
    }
}

// Afficher la grille
void afficher_grille(char grille[TAILLE][TAILLE])
{
    printf("\n+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\n");

    for (int i = 0; i < TAILLE; i++)
    {
        printf("|");

        for (int j = 0; j < TAILLE; j++)
        {
            int num_case = i * TAILLE + j + 1;

            if (grille[i][j] == '.')
            {
                printf(" %3d |", num_case);
            }
            else
            {
                printf("  X  |");
            }
        }

        printf("\n+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\n");
    }
    printf("\n");
}

// Verifier le format de la case
int verifier_format_case(const char *saisie)
{
    int len = strlen(saisie);

    if (len == 0 || len > 3)
    {
        return 0;
    }

    for (int i = 0; i < len; i++)
    {
        if (!isdigit((unsigned char)saisie[i]))
        {
            return 0;
        }
    }

    int num_case = atoi(saisie);

    if (num_case < 1 || num_case > 100)
    {
        return 0;
    }

    return num_case;
}

int main(int argc, char *argv[])
{
    int descripteurSocket;
    struct sockaddr_in sockaddrDistant;
    socklen_t longueurAdresse;

    /*char buffer[]="Hello server!";*/ // buffer stockant le message
    char buffer[256];                  // Le client doit maintenant recevoir un message du serveur au lieu d'envoyer directement Hello server!
    int nb;                            /* nb d’octets écrits et lus */

    char ip_dest[16];
    int port_dest;

    int caseTir; // stock le num de la case choisit par le joueur

    // Variables pour la gestion de la grille - Alexandra
    char grille[TAILLE][TAILLE];
    char saisie[50];
    int ligne, colonne;
    int nbTirs = 0;

    // Pour pouvoir contacter le serveur, le client doit connaître son adresse IP et le port de comunication
    // Ces 2 informations sont passées sur la ligne de commande
    // Si le serveur et le client tournent sur la même machine alors l'IP locale fonctionne : 127.0.0.1
    // Le port d'écoute du serveur est 5000 dans cet exemple, donc en local utiliser la commande :
    // ./client_base_tcp 127.0.0.1 5000
    /*if (argc>1) { */ // si il y a au moins 2 arguments passés en ligne de commande, récupération ip et port

    /*Car notre programme reçoit trois arguments :
    - argv[0] : le nom du programme.
    - argv[1] : l'adresse IP du serveur.
    - argv[2] : le numéro du port.*/
    if (argc == 3)
    {

        strncpy(ip_dest, argv[1], 16);
        sscanf(argv[2], "%d", &port_dest);
    }
    else
    {
        printf("USAGE : %s ip port\n", argv[0]);
        exit(-1);
    }

    // Crée un socket de communication
    descripteurSocket = socket(AF_INET, SOCK_STREAM, 0);
    // Teste la valeur renvoyée par l’appel système socket()
    if (descripteurSocket < 0)
    {
        perror("Erreur en création de la socket..."); // Affiche le message d’erreur
        exit(-1);                                     // On sort en indiquant un code erreur
    }
    printf("Socket créée! (%d)\n", descripteurSocket);

    // Remplissage de sockaddrDistant (structure sockaddr_in identifiant la machine distante)
    // Obtient la longueur en octets de la structure sockaddr_in
    longueurAdresse = sizeof(sockaddrDistant);
    // Initialise à 0 la structure sockaddr_in
    // memset sert à faire une copie d'un octet n fois à partir d'une adresse mémoire donnée
    // ici l'octet 0 est recopié longueurAdresse fois à partir de l'adresse &sockaddrDistant
    memset(&sockaddrDistant, 0x00, longueurAdresse);
    // Renseigne la structure sockaddr_in avec les informations du serveur distant
    sockaddrDistant.sin_family = AF_INET;
    // On choisit le numéro de port d’écoute du serveur
    sockaddrDistant.sin_port = htons(port_dest);
    // On choisit l’adresse IPv4 du serveur
    inet_aton(ip_dest, &sockaddrDistant.sin_addr);

    // Débute la connexion vers le processus serveur distant
    if ((connect(descripteurSocket, (struct sockaddr *)&sockaddrDistant, longueurAdresse)) == -1)
    {
        perror("Erreur de connection avec le serveur distant...");
        close(descripteurSocket);
        exit(-2); // On sort en indiquant un code erreur
    }
    printf("Connexion au serveur %s:%d réussie!\n", ip_dest, port_dest);

    // ANCIEN CODE DU PROFESSEUR
    // Envoi du message

    // switch(nb = write(descripteurSocket, buffer, strlen(buffer))){
    // switch(nb = send(descripteurSocket, buffer, strlen(buffer)+1,0)){
    //     case -1 : /* une erreur ! */
    //         perror("Erreur en écriture...");
    //         close(descripteurSocket);
    //         exit(-3);
    //     case 0 : /* le socket est fermée */
    //         fprintf(stderr, "La socket a été fermée par le serveur !\n\n");
    //         return 0;
    //     default: /* envoi de n octets */
    //         printf("Message %s envoyé! (%d octets)\n\n", buffer, nb);
    // }

    // On ferme la ressource avant de quitter
    // close(descripteurSocket);

    // Reception du message start
    nb = recv(descripteurSocket, buffer, sizeof(buffer) - 1, 0);

    if (nb <= 0)
    {
        printf("Erreur de reception du message\n");
        close(descripteurSocket);
        return 1;
    }

    buffer[nb] = '\0';

    // Verification du message recu
    if (strcmp(buffer, "start") == 0)
    {
        printf("Message recu : %s\n", buffer);
        printf("===== BATAILLE NAVALE V0 =====\n");
    }
    else
    {
        printf("Message inattendu\n");
        close(descripteurSocket);
        return 1;
    }

    // ANCIEN BLOC EN DOUBLE
    // On le desactive car le serveur envoie start une seule fois.

    // Reception du message start
    // nb = recv(descripteurSocket, buffer, sizeof(buffer)-1, 0);

    // if (nb <= 0) {
    //     printf("Erreur de reception du message\n");
    //     close(descripteurSocket);
    //     return 1;
    // }

    // buffer[nb] = '\0';

    // Verification du message recu
    // if (strcmp(buffer, "start") == 0) {
    //     printf("Message recu : %s\n", buffer);
    //     printf("===== BATAILLE NAVALE V0 =====\n");
    // } else {
    //     printf("Message inattendu\n");
    //     close(descripteurSocket);
    //     return 1;
    // }

    // Initialisation et affichage de la grille - Alexandra
    initialiser_grille(grille);
    afficher_grille(grille);

    // NOUVELLE ETAPE : SAISIE ET ENVOI DU TIR
    // Boucle de jeu
    // while(1) {
    while (nbTirs < 100)
    {
        // printf("Tir du serveur : %s\n", buffer);

        // ANCIEN CODE : saisie sans verification
        // printf("Choisissez une case : ");

        // if (scanf("%d", &caseTir) != 1) {
        //     printf("Saisie incorrecte\n");
        //     close(descripteurSocket);
        //     return 1;
        // }

        // NOUVEAU CODE : verification des tirs - Alexandra

        printf("Choisissez une case (1 a 100) ou 'q' pour quitter : ");

        if (scanf("%49s", saisie) != 1)
        {
            break;
        }

        // Quitter la partie
        if (strcmp(saisie, "q") == 0)
        {
            break;
        }

        // Verifier si la case est valide
        caseTir = verifier_format_case(saisie);

        if (caseTir == 0)
        {
            printf("Case invalide ! Choisissez entre 1 et 100.\n");
            continue;
        }

        // Calculer les coordonnees de la case
        ligne = (caseTir - 1) / TAILLE;
        colonne = (caseTir - 1) % TAILLE;

        // Verifier si la case est deja jouee
        if (grille[ligne][colonne] != '.')
        {
            printf("Cette case a deja ete jouee !\n");
            continue;
        }
        // Convertir le numero de case en chaine de caracteres
        sprintf(buffer, "%d", caseTir);

        // Envoyer le tir au serveur
        nb = send(descripteurSocket, buffer, strlen(buffer) + 1, 0);

        if (nb <= 0)
        {
            printf("Erreur d'envoi du tir\n");
            close(descripteurSocket);
            return 1;
        }

        printf("Tir envoye : %d\n", caseTir);

        // Cocher la case jouee
        grille[ligne][colonne] = 'X';

        // Afficher la grille mise a jour
        afficher_grille(grille);

        // Reception du tir adverse
        nb = recv(descripteurSocket, buffer, sizeof(buffer) - 1, 0);

        if (nb <= 0)
        {
            printf("Erreur de reception du tir adverse\n");
            close(descripteurSocket);
            return 1;
        }

        buffer[nb] = '\0';

        // Afficher le tir adverse
        printf("Tir du serveur : %s\n", buffer);

    } // Fin de la boucle de jeu

    // Fermeture de la socket
    close(descripteurSocket);

    return 0;
}
