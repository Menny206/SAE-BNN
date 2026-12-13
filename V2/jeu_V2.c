#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "jeu_V2.h"

// =====================================================
// MOTEUR DE JEU V2 - Aysu
// =====================================================

// 1. Initialiser une grille vide
void initialiser_grille(char grille[TAILLE][TAILLE])
{
    for (int i = 0; i < TAILLE; i++)
    {
        for (int j = 0; j < TAILLE; j++)
        {
            grille[i][j] = VIDE;
        }
    }
}

// 2. Afficher les deux grilles cote a cote
void afficher_grilles(char bateaux[TAILLE][TAILLE],
                      char tirs[TAILLE][TAILLE])
{
    printf("\nGRILLE DES BATEAUX");
    printf("                      GRILLE DES TIRS\n\n");

    for (int i = 0; i < TAILLE; i++)
    {
        // Afficher une ligne de la grille des bateaux
        for (int j = 0; j < TAILLE; j++)
        {
            printf("|%3c", bateaux[i][j]);
        }

        printf("|     ");

        // Afficher une ligne de la grille des tirs
        for (int j = 0; j < TAILLE; j++)
        {
            int num_case = i * TAILLE + j + 1;

            if (tirs[i][j] == VIDE)
            {
                printf("|%3d", num_case);
            }
            else
            {
                printf("|%3c", tirs[i][j]);
            }
        }

        printf("|\n");
    }

    printf("\n");
}

// 2b. Afficher les grilles avec l'identifiant du joueur (1 ou 2)
void afficher_grilles_joueur(int num_joueur,
                             char bateaux[TAILLE][TAILLE],
                             char tirs[TAILLE][TAILLE])
{
    if (num_joueur == 1 || num_joueur == 2)
    {
        printf("\n=== JOUEUR %d ===\n", num_joueur);
    }
    afficher_grilles(bateaux, tirs);
}

// 3. Placer les cinq bateaux aleatoirement
void placer_bateaux(char grille[TAILLE][TAILLE])
{
    int tailles[NB_BATEAUX] = {5, 4, 3, 3, 2};

    for (int b = 0; b < NB_BATEAUX; b++)
    {
        int taille = tailles[b];
        int ligne, colonne, direction;
        int valide;

        do
        {
            // Choisir une position aleatoire
            ligne = rand() % TAILLE;
            colonne = rand() % TAILLE;
            direction = rand() % 2;

            valide = 1;

            // Verifier les limites de la grille
            if (direction == 0 && colonne + taille > TAILLE)
            {
                valide = 0;
            }

            if (direction == 1 && ligne + taille > TAILLE)
            {
                valide = 0;
            }

            // Verifier les chevauchements
            if (valide == 1)
            {
                for (int i = 0; i < taille; i++)
                {
                    if (direction == 0)
                    {
                        if (grille[ligne][colonne + i] != VIDE)
                        {
                            valide = 0;
                        }
                    }
                    else
                    {
                        if (grille[ligne + i][colonne] != VIDE)
                        {
                            valide = 0;
                        }
                    }
                }
            }

        } while (valide == 0);

        // Placer le bateau
        for (int i = 0; i < taille; i++)
        {
            if (direction == 0)
            {
                grille[ligne][colonne + i] = BATEAU;
            }
            else
            {
                grille[ligne + i][colonne] = BATEAU;
            }
        }
    }
}

// 4. Verifier le format de la saisie
int verifier_format_case(const char *saisie)
{
    if (saisie == NULL)
    {
        return 0;
    }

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

    int numero = atoi(saisie);

    if (numero < 1 || numero > NB_CASES)
    {
        return 0;
    }

    return numero;
}

// 5. Verifier si une case est disponible
int case_disponible(char grille[TAILLE][TAILLE],
                    int numero)
{
    if (numero < 1 || numero > NB_CASES)
    {
        return 0;
    }

    int ligne = (numero - 1) / TAILLE;
    int colonne = (numero - 1) % TAILLE;

    if (grille[ligne][colonne] == VIDE)
    {
        return 1;
    }

    return 0;
}

// 6. Memoriser un nouveau tir
void memoriser_tir(char tirs[TAILLE][TAILLE],
                   int numero)
{
    if (case_disponible(tirs, numero) == 1)
    {
        int ligne = (numero - 1) / TAILLE;
        int colonne = (numero - 1) % TAILLE;

        tirs[ligne][colonne] = EN_ATTENTE;
    }
}

// 7. Appliquer un tir adverse
char recevoir_tir(char bateaux[TAILLE][TAILLE],
                  int numero)
{
    // Verifier les limites
    if (numero < 1 || numero > NB_CASES)
    {
        return '\0';
    }

    // Calculer les coordonnees
    int ligne = (numero - 1) / TAILLE;
    int colonne = (numero - 1) % TAILLE;

    // Si le tir touche un bateau
    if (bateaux[ligne][colonne] == BATEAU)
    {
        bateaux[ligne][colonne] = TOUCHE;
        return TOUCHE;
    }

    // Si le tir tombe dans l'eau
    if (bateaux[ligne][colonne] == VIDE)
    {
        bateaux[ligne][colonne] = RATE;
        return RATE;
    }

    // Si la case a deja ete touchee ou jouee
    return '\0';
}

// 8. Mettre a jour le resultat d'un tir
void maj_grille_tirs(char tirs[TAILLE][TAILLE],
                     int numero, char resultat)
{
    // Verifier les limites
    if (numero < 1 || numero > NB_CASES)
    {
        return;
    }

    // Verifier le resultat recu
    if (resultat != TOUCHE && resultat != RATE)
    {
        return;
    }

    int ligne = (numero - 1) / TAILLE;
    int colonne = (numero - 1) % TAILLE;

    // Modifier uniquement un tir en attente
    if (tirs[ligne][colonne] == EN_ATTENTE)
    {
        tirs[ligne][colonne] = resultat;
    }
}

// 9. Verifier si tous les bateaux sont coules
int tous_bateaux_coules(char bateaux[TAILLE][TAILLE])
{
    for (int i = 0; i < TAILLE; i++)
    {
        for (int j = 0; j < TAILLE; j++)
        {
            // Il reste une case de bateau intacte
            if (bateaux[i][j] == BATEAU)
            {
                return 0;
            }
        }
    }

    // Toutes les cases des bateaux sont touchees
    return 1;
}

// 10. Choisir un tir aleatoire disponible
int tir_aleatoire(char tirs[TAILLE][TAILLE])
{
    int cases_libres[NB_CASES];
    int compteur = 0;

    // Recuperer toutes les cases disponibles
    for (int numero = 1; numero <= NB_CASES; numero++)
    {
        if (case_disponible(tirs, numero) == 1)
        {
            cases_libres[compteur] = numero;
            compteur++;
        }
    }

    // Verifier s'il reste des cases disponibles
    if (compteur == 0)
    {
        return 0;
    }

    // Choisir une case disponible au hasard
    int indice = rand() % compteur;

    return cases_libres[indice];
}