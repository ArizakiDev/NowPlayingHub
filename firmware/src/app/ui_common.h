// Dates en toutes lettres
#pragma once

static const char* const DAY_L[7] = { "Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi" };
static const char* const DAY_S[7] = { "Dim", "Lun", "Mar", "Mer", "Jeu", "Ven", "Sam" };
static const char* const MONTHS[12] = { "janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre" };

static void dateTxt(char* b, const struct tm& t) { sprintf(b, "%s %d%s %s", DAY_L[t.tm_wday], t.tm_mday, t.tm_mday == 1 ? "er" : "", MONTHS[t.tm_mon]); }
