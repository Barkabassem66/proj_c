#include "booking.h"
#include <string.h>

#define ROOMS_FILE   "salles.cfg"
#define RES_FILE     "reservations.dat"
#define INVOICES_DIR "factures"

static void clear_stdin(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {}
}

static void read_line(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    if (fgets(buf, (int)size, stdin) != NULL) {
        buf[strcspn(buf, "\r\n")] = '\0';
    } else {
        buf[0] = '\0';
    }
}

int main(void) {
    bookingSys sys;
    if (initiliser(&sys, ROOMS_FILE, RES_FILE) != 0) {
        fprintf(stderr, "Erreur initialisation du systeme.\n");
        return EXIT_FAILURE;
    }

    int choix = -1;
    while (1) {
        printf("\n1. Lister les salles\n");
        printf("2. Nouvelle reservation\n");
        printf("3. Lister les reservations\n");
        printf("4. Annuler une reservation\n");
        printf("5. Statistiques\n");
        printf("0. Quitter\n");
        printf("Choix : ");

        if (scanf("%d", &choix) != 1) {
            clear_stdin();
            continue;
        }
        clear_stdin();

        if (choix == 0) {
            save_reserv(RES_FILE, &sys);
            break;
        } else if (choix == 1) {
            for (int i = 0; i < sys.room_count; i++) {
                const salle *s = &sys.salles[i];
                printf("#%d | %-15s | Cap: %2d | Tarif: %d/h | %s\n",
                       i + 1, s->nom, s->capacite, s->tarif_horaire, s->equipement);
            }
        } else if (choix == 2) {
            char client[100], salle_nom[100], date_str[20], h_deb[10], h_fin[10];
            int nb = 0;

            read_line("Client : ", client, sizeof(client));
            read_line("Salle : ", salle_nom, sizeof(salle_nom));
            read_line("Date (YYYY-MM-DD) : ", date_str, sizeof(date_str));
            read_line("Heure debut (HH:MM) : ", h_deb, sizeof(h_deb));
            read_line("Heure fin (HH:MM) : ", h_fin, sizeof(h_fin));
            printf("Nombre de personnes : ");
            if (scanf("%d", &nb) != 1) {
                clear_stdin();
                continue;
            }
            clear_stdin();

            reservation created;
            char msg[256];
            if (create_reservation(&sys, RES_FILE, client, salle_nom, date_str,
                                   h_deb, h_fin, nb, &created, msg, sizeof(msg)) == 0) {
                save_tarif(&sys, &created, INVOICES_DIR);
                printf("Reservation #%d creee (Tarif: %.2f). Facture generee.\n",
                       created.id, created.tarif);
            } else {
                printf("Refus : %s\n", msg);
            }
        } else if (choix == 3) {
            for (int i = 0; i < sys.reservation_count; i++) {
                const reservation *r = &sys.reservations[i];
                const char *rname = (r->salle >= 0 && r->salle < sys.room_count)
                                    ? sys.salles[r->salle].nom : "?";
                printf("#%03d | %-15s | %-14s | %04d-%02d-%02d | %02d:%02d-%02d:%02d | %.2f | %s\n",
                       r->id, r->nom_client, rname,
                       r->date.annee, r->date.mois, r->date.jour,
                       r->heure_debut / 60, r->heure_debut % 60,
                       r->heure_fin / 60, r->heure_fin % 60,
                       r->tarif, r->statut);
            }
        } else if (choix == 4) {
            int id = 0;
            char cur_d[20], cur_t[10];
            printf("ID reservation : ");
            if (scanf("%d", &id) != 1) {
                clear_stdin();
                continue;
            }
            clear_stdin();
            read_line("Date actuelle (YYYY-MM-DD) : ", cur_d, sizeof(cur_d));
            read_line("Heure actuelle (HH:MM) : ", cur_t, sizeof(cur_t));

            double penalty = 0.0;
            char msg[256];
            cancel_reservation(&sys, RES_FILE, id, cur_d, cur_t, &penalty, msg, sizeof(msg));
            printf("%s\n", msg);
        } else if (choix == 5) {
            print_statistics(&sys);
        }
    }

    return EXIT_SUCCESS;
}
