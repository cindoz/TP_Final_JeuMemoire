
import random
import time
from threading import Lock

ACTIONS = {
    "facile": ["HAUT", "BAS", "GAUCHE", "DROITE", "APPUI", "TOUCHER"],
    "difficile": ["HAUT", "BAS", "GAUCHE", "DROITE", "APPUI", "TOUCHER", "SON"],
}
mode = "facile"
verrou = Lock()
connecte = False
score, vies, niveau, chances = 0, 3, 1, 3
sequence, reponses = [], []
phase, message, derniere_action = "ATTENTE", "Commencez une partie.", "Aucune"
fin_phase = temps_memorisation = 0


def nouvelle_manche():
    global sequence, reponses, chances, phase, message
    global fin_phase, temps_memorisation, derniere_action
    longueur = min(3 + (niveau - 1) // 2, 8)
    sequence = random.choices(ACTIONS[mode], k=longueur)
    if mode == "difficile" and "SON" not in sequence:
        sequence[random.randrange(longueur)] = "SON"
    reponses = []
    chances = 3
    temps_memorisation = 2 * longueur
    phase = "MEMORISATION"
    message = "Mémorisez la séquence."
    derniere_action = "Aucune"
    fin_phase = time.monotonic() + temps_memorisation


def demarrer_partie(mode_choisi="facile"):
    global score, vies, niveau, mode
    with verrou:
        if not connecte or mode_choisi not in ACTIONS:
            return False
        mode = mode_choisi
        score, vies, niveau = 0, 3, 1
        nouvelle_manche()
        return True


def rejouer_partie():
    global vies
    with verrou:
        if not connecte or phase != "TERMINE":
            return False
        vies = 3
        nouvelle_manche()
        return True


def quitter_partie():
    global score, vies, niveau, chances, sequence, reponses
    global phase, message, derniere_action, fin_phase, temps_memorisation
    with verrou:
        score, vies, niveau, chances = 0, 3, 1, 3
        sequence, reponses = [], []
        phase, message, derniere_action = (
            "ATTENTE", "Commencez une partie.", "Aucune"
        )
        fin_phase = temps_memorisation = 0


def actualiser_phase():
    global phase, message, fin_phase
    if phase == "MEMORISATION" and time.monotonic() >= fin_phase:
        phase, message, fin_phase = "REPRODUCTION", "Reproduisez la séquence.", 0
    elif phase == "RESULTAT" and time.monotonic() >= fin_phase:
        nouvelle_manche()


def modifier_connexion(etat):
    global connecte, phase, message, fin_phase
    with verrou:
        connecte = etat
        if not etat and phase in ("MEMORISATION", "REPRODUCTION", "RESULTAT"):
            phase, message, fin_phase = "PAUSE", "ESP32 déconnecté.", 0
        elif etat and phase == "PAUSE":
            nouvelle_manche()


def traiter_action(action):
    global score, vies, niveau, chances, phase, message
    global derniere_action, fin_phase
    with verrou:
        actualiser_phase()
        if not connecte or phase != "REPRODUCTION" or action not in ACTIONS[mode]:
            return
        derniere_action = action
        if action != sequence[len(reponses)]:
            if chances > 0:
                chances -= 1
                message = (
                    f"Mauvaise action ! Réessayez ce geste. "
                    f"Chances restantes : {chances}."
                )
                return "MAUVAIS"
            vies -= 1
            if vies == 0:
                phase, message, fin_phase = "TERMINE", "Partie terminée !", 0
                return "FIN_PARTIE"
            else:
                phase, message, fin_phase = (
                    "RESULTAT",
                    "Une vie perdue. Nouvelle séquence...",
                    time.monotonic() + 0.8,
                )
            return "MAUVAIS"
        reponses.append(action)
        if len(reponses) == len(sequence):
            score += 10
            niveau += 1
            phase, message, fin_phase = (
                "RESULTAT",
                "Séquence réussie ! +10 points.",
                time.monotonic() + 0.8,
            )
            return "SEQUENCE_REUSSIE"
        else:
            message = "Bonne action ! Continuez."
        return "BON"


def simuler_niveau():
    global score, niveau
    with verrou:
        if not connecte or phase not in ("MEMORISATION", "REPRODUCTION", "RESULTAT"):
            return False
        score += 10
        niveau += 1
        nouvelle_manche()
        return True


def simuler_niveau_precedent():
    global score, niveau
    with verrou:
        if not connecte or phase not in ("MEMORISATION", "REPRODUCTION", "RESULTAT"):
            return False
        if niveau <= 1:
            return False
        score = max(0, score - 10)
        niveau -= 1
        nouvelle_manche()
        return True


def obtenir_etat():
    with verrou:
        actualiser_phase()
        return f"{score}|{vies}|{niveau}"


def obtenir_etat_web():
    with verrou:
        actualiser_phase()
        return {
            "mode": mode,
            "score": score,
            "vies": vies,
            "niveau": niveau,
            "chances": chances,
            "phase": phase,
            "message": message,
            "connecte": connecte,
            "derniere_action": derniere_action,
            "sequence": sequence.copy() if phase == "MEMORISATION" else [],
            "longueur_sequence": len(sequence),
            "reponses": reponses.copy(),
            "temps_memorisation": temps_memorisation,
            "temps_restant": max(0, fin_phase - time.monotonic()),
        }
