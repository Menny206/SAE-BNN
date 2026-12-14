#ifndef JEU_V3_H
#define JEU_V3_H

// CONSTANTES DU JEU - V3
#define TAILLE 10
#define NB_CASES 100
#define NB_BATEAUX 5

// SYMBOLES DES GRILLES
#define VIDE '.'
#define BATEAU 'B'
#define TOUCHE 'T'
#define RATE 'O'
#define EN_ATTENTE 'X'

// 1. Initialiser une grille vide
void initialiser_grille(char grille[TAILLE][TAILLE]);

// 2. Placer les bateaux aleatoirement
void placer_bateaux(char grille[TAILLE][TAILLE]);

// 3. Afficher les deux grilles (avec ou sans bandeau joueur)
void afficher_grilles(char bateaux[TAILLE][TAILLE],
                      char tirs[TAILLE][TAILLE]);
void afficher_grilles_joueur(int num_joueur,
                             char bateaux[TAILLE][TAILLE],
                             char tirs[TAILLE][TAILLE]);

// 4. Verifier le format de la saisie
int verifier_format_case(const char *saisie);

// 5. Verifier si une case est disponible
int case_disponible(char grille[TAILLE][TAILLE], int numero);

// 6. Memoriser un nouveau tir
void memoriser_tir(char tirs[TAILLE][TAILLE], int numero);

// 7. Appliquer un tir adverse
char recevoir_tir(char bateaux[TAILLE][TAILLE], int numero);

// 8. Mettre a jour le resultat d'un tir
void maj_grille_tirs(char tirs[TAILLE][TAILLE],
                     int numero, char resultat);

// 9. Verifier si tous les bateaux sont coules
int tous_bateaux_coules(char bateaux[TAILLE][TAILLE]);

// 10. Choisir un tir aleatoire disponible
int tir_aleatoire(char tirs[TAILLE][TAILLE]);

/* Fonctions V3 - Mode Spectateur */
void afficher_grilles_spectateur(char tirsJ1[TAILLE][TAILLE],
                                 char tirsJ2[TAILLE][TAILLE]);

int traiter_message_spectateur(const char *msg,
                               char tirsJ1[TAILLE][TAILLE],
                               char tirsJ2[TAILLE][TAILLE],
                               int *dernierTirJ1,
                               int *dernierTirJ2);

#endif