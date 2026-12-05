#include "booking.c"
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MAKE_DIR(path) mkdir(path, 0755)
#endif

static int fill_date(const char *date_str, dates *out) {
    int j = 0, m = 0, a = 0;
    if (!date_str || !out || sscanf(date_str, "%d-%d-%d", &a, &m, &j) != 3) {
        return -1;
    }
    if (a < 1900 || m < 1 || m > 12 || j < 1 || j > 31) {
        return -1;
    }
    out->annee = a;
    out->mois  = m;
    out->jour  = j;
    out->heure = 0;
    out->min   = 0;
    return 0;
}

static int to_min(const char *hhmm) {
    int h = 0, m = 0;
    if (!hhmm || sscanf(hhmm, "%d:%d", &h, &m) != 2) {
        return -1;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) {
        return -1;
    }
    return h * 60 + m;
}

static void to_hhmm(int total_min, char *hhmm, size_t size) {
    if (total_min < 0) total_min = 0;
    int h = (total_min / 60) % 24;
    int m = total_min % 60;
    snprintf(hhmm, size, "%02d:%02d", h, m);
}

static int same_day(const dates *a, const dates *b) {
    return (a->annee == b->annee && a->mois == b->mois && a->jour == b->jour);
}

static int datetime_to_epoch(const dates *d, int minutes_of_day, time_t *out) {
    struct tm tmv;
    memset(&tmv, 0, sizeof(tmv));
    tmv.tm_year = d->annee - 1900;
    tmv.tm_mon  = d->mois - 1;
    tmv.tm_mday = d->jour;
    tmv.tm_hour = minutes_of_day / 60;
    tmv.tm_min  = minutes_of_day % 60;
    tmv.tm_sec  = 0;
    tmv.tm_isdst = -1;

    time_t ep = mktime(&tmv);
    if (ep == (time_t)-1) return -1;
    *out = ep;
    return 0;
}

static int find_room_index(const bookingSys *sys, const char *room_name) {
    if (!sys || !room_name) return -1;
    for (int i = 0; i < sys->room_count; i++) {
        if (strcmp(sys->salles[i].nom, room_name) == 0) {
            return i;
        }
    }
    return -1;
}

static void rooms(bookingSys *sys) {
    sys->room_count = 0;

    salle s1 = {"salle A", 15, 40, "Projecteur 4K, Tableau blanc, Wi-Fi"};
    salle s2 = {"salle B", 30, 60, "Double ecran, Climatisation, Wi-Fi"};
    salle s3 = {"salle C", 10, 25, "Ecran HDMI, Prises USB-C, Wi-Fi"};
    salle s4 = {"salle D", 20, 35, "Projecteur 4K, Climatisation, Wi-Fi"};
    salle s5 = {"salle E", 7,  20, "Tableau blanc, Projecteur 4K"};

    sys->salles[sys->room_count++] = s1;
    sys->salles[sys->room_count++] = s2;
    sys->salles[sys->room_count++] = s3;
    sys->salles[sys->room_count++] = s4;
    sys->salles[sys->room_count++] = s5;
}

int save_rooms(const char *filename, const bookingSys *sys) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        perror("Erreur ouverture fichier salles");
        return -1;
    }

    fprintf(fp, "nom|capacite|tarif_horaire|equipement\n");
    for (int i = 0; i < sys->room_count; i++) {
        const salle *s = &sys->salles[i];
        fprintf(fp, "%s|%d|%d|%s\n", s->nom, s->capacite, s->tarif_horaire, s->equipement);
    }

    fclose(fp);
    return 0;
}

int load_rooms(const char *filename, bookingSys *sys) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        rooms(sys);
        return save_rooms(filename, sys);
    }

    sys->room_count = 0;
    char line[NBR_MAX_EQUIP + 256];
    while (fgets(line, sizeof(line), fp) != NULL && sys->room_count < MAX_ROOMS) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0' || line[0] == '#') continue;

        char *p1 = strchr(line, '|');
        if (!p1) continue;
        *p1 = '\0';

        char *p2 = strchr(p1 + 1, '|');
        if (!p2) continue;
        *p2 = '\0';

        char *p3 = strchr(p2 + 1, '|');
        if (!p3) continue;
        *p3 = '\0';

        salle s = {0};
        snprintf(s.nom, sizeof(s.nom), "%s", line);
        if (sscanf(p1 + 1, "%d", &s.capacite) != 1) continue;
        if (sscanf(p2 + 1, "%d", &s.tarif_horaire) != 1) continue;
        snprintf(s.equipement, sizeof(s.equipement), "%s", p3 + 1);

        if (s.nom[0] != '\0' && s.capacite > 0 && s.tarif_horaire >= 0) {
            sys->salles[sys->room_count++] = s;
        }
    }

    fclose(fp);

    if (sys->room_count == 0) {
        rooms(sys);
        return save_rooms(filename, sys);
    }

    return 0;
}

int save_reserv(const char *filename, const bookingSys *sys) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        perror("Erreur ouverture fichier reservations");
        return -1;
    }

    for (int i = 0; i < sys->reservation_count; i++) {
        const reservation *r = &sys->reservations[i];
        fprintf(fp, "%d|%s|%d|%04d-%02d-%02d|%d|%d|%d|%.2f|%s\n",
                r->id,
                r->nom_client,
                r->salle,
                r->date.annee,
                r->date.mois,
                r->date.jour,
                r->heure_debut,
                r->heure_fin,
                r->nbr_personne,
                r->tarif,
                r->statut);
    }

    fclose(fp);
    return 0;
}

int load_reserv(const char *filename, bookingSys *sys) {
    sys->reservation_count = 0;
    sys->next_id = 1;

    FILE *fp = fopen(filename, "r");
    if (!fp) {
        return save_reserv(filename, sys);
    }

    char line[512];
    while (fgets(line, sizeof(line), fp) != NULL && sys->reservation_count < MAX_RESERVATIONS) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0' || line[0] == '#') continue;

        reservation r = {0};
        int parsed = sscanf(line, "%d|%99[^|]|%d|%d-%d-%d|%d|%d|%d|%f|%49s",
                            &r.id,
                            r.nom_client,
                            &r.salle,
                            &r.date.annee,
                            &r.date.mois,
                            &r.date.jour,
                            &r.heure_debut,
                            &r.heure_fin,
                            &r.nbr_personne,
                            &r.tarif,
                            r.statut);

        if (parsed == 11) {
            r.date.heure = r.heure_debut / 60;
            r.date.min   = r.heure_debut % 60;
            sys->reservations[sys->reservation_count++] = r;
            if (r.id >= sys->next_id) {
                sys->next_id = r.id + 1;
            }
        }
    }

    fclose(fp);
    return 0;
}

int initiliser(bookingSys *sys, const char *rooms_file, const char *res_file) {
    if (!sys) return -1;
    memset(sys, 0, sizeof(*sys));
    sys->next_id = 1;

    if (load_rooms(rooms_file, sys) != 0) return -1;
    if (load_reserv(res_file, sys) != 0) return -1;
    return 0;
}

const salle *find_room(const bookingSys *sys, const char *room_name) {
    int idx = find_room_index(sys, room_name);
    if (idx < 0) return NULL;
    return &sys->salles[idx];
}

int check_availability(const bookingSys *sys,
                       const char *room_name,
                       const char *date,
                       const char *heure_debut,
                       const char *heure_fin,
                       int nombre_personnes,
                       char *reason_out,
                       size_t reason_size) {
    int room_idx = find_room_index(sys, room_name);
    if (room_idx < 0) {
        snprintf(reason_out, reason_size, "Salle '%s' introuvable.", room_name);
        return 0;
    }

    const salle *s = &sys->salles[room_idx];
    if (nombre_personnes <= 0) {
        snprintf(reason_out, reason_size, "Nombre de personnes invalide.");
        return 0;
    }

    if (nombre_personnes > s->capacite) {
        snprintf(reason_out, reason_size,
                 "Capacite insuffisante (%d demandes / %d max).",
                 nombre_personnes, s->capacite);
        return 0;
    }

    dates target_date;
    if (fill_date(date, &target_date) != 0) {
        snprintf(reason_out, reason_size, "Format de date invalide (attendu YYYY-MM-DD).");
        return 0;
    }

    int start_min = to_min(heure_debut);
    int end_min   = to_min(heure_fin);
    if (start_min < 0 || end_min < 0 || end_min <= start_min) {
        snprintf(reason_out, reason_size, "Creneau horaire invalide.");
        return 0;
    }

    for (int i = 0; i < sys->reservation_count; i++) {
        const reservation *r = &sys->reservations[i];
        if (strcmp(r->statut, "ANNULEE") == 0) continue;
        if (r->salle != room_idx) continue;
        if (!same_day(&r->date, &target_date)) continue;

        if (start_min < r->heure_fin && end_min > r->heure_debut) {
            snprintf(reason_out, reason_size,
                     "Conflit avec la reservation #%d.", r->id);
            return 0;
        }
    }

    snprintf(reason_out, reason_size, "Disponible.");
    return 1;
}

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
                       size_t err_size) {
    if (sys->reservation_count >= MAX_RESERVATIONS) {
        snprintf(err_out, err_size, "Nombre maximum de reservations atteint.");
        return -1;
    }

    if (!check_availability(sys, salle_nom, date, heure_debut, heure_fin,
                            nombre_personnes, err_out, err_size)) {
        return -1;
    }

    int room_idx = find_room_index(sys, salle_nom);
    const salle *s = &sys->salles[room_idx];

    dates d;
    fill_date(date, &d);
    int start_min = to_min(heure_debut);
    int end_min   = to_min(heure_fin);
    float duree_h = (float)(end_min - start_min) / 60.0f;

    reservation r = {0};
    r.id = sys->next_id++;
    snprintf(r.nom_client, sizeof(r.nom_client), "%s", nom_client);
    r.salle = room_idx;
    r.date = d;
    r.date.heure = start_min / 60;
    r.date.min   = start_min % 60;
    r.heure_debut = start_min;
    r.heure_fin   = end_min;
    r.nbr_personne = nombre_personnes;
    r.tarif = (float)s->tarif_horaire * duree_h;
    snprintf(r.statut, sizeof(r.statut), "CONFIRMEE");

    sys->reservations[sys->reservation_count++] = r;

    if (save_reserv(res_file, sys) != 0) {
        snprintf(err_out, err_size, "Erreur lors de la sauvegarde automatique.");
        return -1;
    }

    if (created_out) {
        *created_out = r;
    }

    return 0;
}

int save_tarif(const bookingSys *sys, const reservation *res, const char *invoices_dir) {
    if (!sys || !res) return -1;
    MAKE_DIR(invoices_dir);

    char path[256];
    snprintf(path, sizeof(path), "%s/facture_RES%03d.txt", invoices_dir, res->id);

    FILE *fp = fopen(path, "w");
    if (!fp) {
        perror("Erreur creation facture");
        return -1;
    }

    const char *room_name = (res->salle >= 0 && res->salle < sys->room_count)
                            ? sys->salles[res->salle].nom
                            : "Inconnue";

    char h_deb[8], h_fin[8];
    to_hhmm(res->heure_debut, h_deb, sizeof(h_deb));
    to_hhmm(res->heure_fin, h_fin, sizeof(h_fin));
    float duree_h = (float)(res->heure_fin - res->heure_debut) / 60.0f;

    fprintf(fp, "========================================\n");
    fprintf(fp, "         FACTURE RESERVATION #%03d      \n", res->id);
    fprintf(fp, "========================================\n");
    fprintf(fp, "Client  : %s\n", res->nom_client);
    fprintf(fp, "Salle   : %s\n", room_name);
    fprintf(fp, "Date    : %04d-%02d-%02d (%s - %s)\n",
            res->date.annee, res->date.mois, res->date.jour, h_deb, h_fin);
    fprintf(fp, "Duree   : %.2f h\n", duree_h);
    fprintf(fp, "Montant : %.2f\n", res->tarif);
    fprintf(fp, "Statut  : %s\n", res->statut);
    fprintf(fp, "========================================\n");

    fclose(fp);
    return 0;
}

int cancel_reservation(bookingSys *sys,
                       const char *res_file,
                       int reservation_id,
                       const char *current_date,
                       const char *current_time,
                       double *penalty_out,
                       char *msg_out,
                       size_t msg_size) {
    for (int i = 0; i < sys->reservation_count; i++) {
        reservation *r = &sys->reservations[i];
        if (r->id == reservation_id) {
            if (strcmp(r->statut, "ANNULEE") == 0) {
                snprintf(msg_out, msg_size, "Reservation #%d deja annulee.", reservation_id);
                return -1;
            }

            dates cur_d;
            int cur_min = to_min(current_time);
            time_t now_ep = 0, start_ep = 0;
            double penalty = 0.0;

            if (fill_date(current_date, &cur_d) == 0 && cur_min >= 0 &&
                datetime_to_epoch(&cur_d, cur_min, &now_ep) == 0 &&
                datetime_to_epoch(&r->date, r->heure_debut, &start_ep) == 0) {
                double hours_before = difftime(start_ep, now_ep) / 3600.0;
                if (hours_before < 24.0) {
                    penalty = (double)r->tarif * 0.30;
                }
            }

            snprintf(r->statut, sizeof(r->statut), "ANNULEE");
            if (penalty_out) *penalty_out = penalty;

            if (save_reserv(res_file, sys) != 0) {
                snprintf(msg_out, msg_size, "Erreur sauvegarde apres annulation.");
                return -1;
            }

            snprintf(msg_out, msg_size,
                     "Reservation #%d annulee. Frais d'annulation : %.2f.",
                     reservation_id, penalty);
            return 0;
        }
    }

    snprintf(msg_out, msg_size, "Reservation #%d introuvable.", reservation_id);
    return -1;
}

void print_statistics(const bookingSys *sys) {
    printf("\n================ STATISTIQUES ================\n");

    double ca_salle[MAX_ROOMS] = {0.0};
    int nb_salle[MAX_ROOMS] = {0};

    for (int i = 0; i < sys->reservation_count; i++) {
        const reservation *r = &sys->reservations[i];
        if (strcmp(r->statut, "ANNULEE") == 0) continue;
        if (r->salle >= 0 && r->salle < sys->room_count) {
            ca_salle[r->salle] += (double)r->tarif;
            nb_salle[r->salle]++;
        }
    }

    int best_idx = -1;
    printf("\n--- Chiffre d'affaires et popularite par salle ---\n");
    for (int s = 0; s < sys->room_count; s++) {
        printf("  * %-16s : %2d resa | CA = %8.2f\n",
               sys->salles[s].nom, nb_salle[s], ca_salle[s]);
        if (best_idx == -1 || nb_salle[s] > nb_salle[best_idx]) {
            best_idx = s;
        }
    }

    if (best_idx >= 0 && nb_salle[best_idx] > 0) {
        printf("  -> Salle la plus populaire : %s (%d resa)\n",
               sys->salles[best_idx].nom, nb_salle[best_idx]);
    }

    int months_ym[MAX_RESERVATIONS] = {0};
    int months_cnt[MAX_RESERVATIONS] = {0};
    int m_count = 0;

    for (int i = 0; i < sys->reservation_count; i++) {
        const reservation *r = &sys->reservations[i];
        if (strcmp(r->statut, "ANNULEE") == 0) continue;

        int ym = r->date.annee * 100 + r->date.mois;
        int found = -1;
        for (int k = 0; k < m_count; k++) {
            if (months_ym[k] == ym) {
                found = k;
                break;
            }
        }
        if (found >= 0) {
            months_cnt[found]++;
        } else if (m_count < MAX_RESERVATIONS) {
            months_ym[m_count] = ym;
            months_cnt[m_count] = 1;
            m_count++;
        }
    }

    printf("\n--- Reservations par mois ---\n");
    for (int k = 0; k < m_count; k++) {
        printf("  * %04d-%02d : %d reservation(s)\n",
               months_ym[k] / 100, months_ym[k] % 100, months_cnt[k]);
    }
    printf("==============================================\n");
}
