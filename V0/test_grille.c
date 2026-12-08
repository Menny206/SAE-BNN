#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define TAILLE 10

// ============================================================================
// FONCTIONS DE GESTION DE LA GRILLE V0 - Auteure : Alexandra
// ============================================================================

/**
 * Initialise la grille 10x10 avec des '.' (cases libres)
 */
void initialiser_grille(char grille[TAILLE][TAILLE]) {
    for (int i = 0; i < TAILLE; i++) {
        for (int j = 0; j < TAILLE; j++) {
            grille[i][j] = '.';
        }
    }
}

/**
 * Affiche la grille avec les numéros de 1 à 100 pour les cases libres,
 * et 'X' pour les cases déjà cochées (comme sur votre maquette).
 */
void afficher_grille(char grille[TAILLE][TAILLE]) {
    printf("\n+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\n");
    for (int i = 0; i < TAILLE; i++) {
        printf("|");
        for (int j = 0; j < TAILLE; j++) {
            int num_case = i * TAILLE + j + 1;
            if (grille[i][j] == '.') {
                printf(" %3d |", num_case); // Affiche le numéro (1 à 100)
            } else {
                printf("  X  |");          // Affiche X si la case est jouée
            }
        }
        printf("\n+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\n");
    }
    printf("\n");
}

/**
 * Vérifie que la saisie est uniquement un nombre entier entre 1 et 100.
 * Retourne le numéro (1..100) si valide, 0 sinon.
 */
int verifier_format_case(const char *saisie) {
    int len = strlen(saisie);
    if (len == 0 || len > 3) {
        return 0;
    }

    // Refuse les signes '-', les lettres ou les espaces
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)saisie[i])) {
            return 0;
        }
    }

    int num_case = atoi(saisie);
    if (num_case < 1 || num_case > 100) {
        return 0;
    }

    return num_case;
}

/**
 * Vérifie si le tir est autorisé (valide et case non déjà jouée).
 * Coche la case et retourne 1 si accepté, ou retourne 0 si refusé.
 */
int jouer_tir(char grille[TAILLE][TAILLE], const char *saisie) {
    int num_case = verifier_format_case(saisie);

    // 1. Test des bornes et du format (refuse 0, 101, -5, du texte...)
    if (num_case == 0) {
        printf("Tir refuse : entrez un nombre valide entre 1 et 100.\n");
        return 0;
    }

    // 2. Conversion en coordonnées ligne/colonne
    int ligne = (num_case - 1) / TAILLE;
    int colonne = (num_case - 1) % TAILLE;

    // 3. Test si la case est déjà cochée
    if (grille[ligne][colonne] != '.') {
        printf("Tir refuse : la case %d a deja ete jouee !\n", num_case);
        return 0;
    }

    // 4. Tir accepté
    grille[ligne][colonne] = 'X';
    return 1;
}

// ============================================================================
// PROGRAMME DE TEST (pour valider tes 10 tests fonctionnels)
// ============================================================================
int main() {
    char grille[TAILLE][TAILLE];
    char saisie[50];

    initialiser_grille(grille);
    afficher_grille(grille);

    while (1) {
        printf("Choisissez une case (1 a 100) ou 'q' pour quitter : ");
        if (scanf("%49s", saisie) != 1) {
            break;
        }

        if (strcmp(saisie, "q") == 0) {
            break;
        }

        if (jouer_tir(grille, saisie)) {
            printf("Tir accepte !\n");
            afficher_grille(grille);
        }
    }

    return 0;
}