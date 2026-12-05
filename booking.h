#ifndef BOOKING_H
#define BOOKING_H

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>

#define NBR_MAX_EQUIP    1000
#define MAX_ROOMS        50
#define MAX_RESERVATIONS 1000

typedef struct {
    int jour;
    int mois;
    int annee;
    int heure;
    int min;
} dates;

typedef struct {
    int id;
    char nom_client[100];
    int salle;
    dates date;
    int heure_debut;
    int heure_fin;
    int nbr_personne;
    float tarif;
    char statut[50];
} reservation;

typedef struct {
    char nom[100];
    int capacite;
    int tarif_horaire;
    char equipement[NBR_MAX_EQUIP];
} salle;

typedef struct {
    salle salles[MAX_ROOMS];
    int room_count;
    reservation reservations[MAX_RESERVATIONS];
    int reservation_count;
    int next_id;
} bookingSys;

int initiliser(bookingSys *sys, const char *rooms_file, const char *res_file);
int load_rooms(const char *filename, bookingSys *sys);
int save_rooms(const char *filename, const bookingSys *sys);
int load_reserv(const char *filename, bookingSys *sys);
int save_reserv(const char *filename, const bookingSys *sys);

const salle *find_room(const bookingSys *sys, const char *room_name);
int check_availability(const bookingSys *sys,
                       const char *room_name,
                       const char *date,
                       const char *heure_debut,
                       const char *heure_fin,
                       int nombre_personnes,
                       char *reason_out,
                       size_t reason_size);

int create_reservation(bookingSys *sys,
                       const char *res_file,
                       const char *nom_client,
                       const char *salle_nom,
                       const char *date,
                       const char *heure_debut,
                       const char *heure_fin,
                       int nombre_personnes,
                       reservation *created_out,
                       char *err_out,
                       size_t err_size);

int save_tarif(const bookingSys *sys, const reservation *res, const char *invoices_dir);

int cancel_reservation(bookingSys *sys,
                       const char *res_file,
                       int reservation_id,
                       const char *current_date,
                       const char *current_time,
                       double *penalty_out,
                       char *msg_out,
                       size_t msg_size);

void print_statistics(const bookingSys *sys);

#endif /* BOOKING_H */
