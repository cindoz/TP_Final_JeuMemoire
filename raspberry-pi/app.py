import asyncio
from threading import Thread

from flask import Flask, abort, jsonify, render_template, request

from ble_manager import communiquer_avec_esp32
from game import demarrer_partie, obtenir_etat_web, quitter_partie, simuler_niveau, simuler_niveau_precedent, rejouer_partie

app = Flask(__name__)


@app.get("/")
def accueil():
    return render_template("accueil.html")


@app.get("/jeu")
def jeu():
    mode = request.args.get("mode", "facile")
    if mode not in ("facile", "difficile"):
        abort(404)
    return render_template("jeu.html", mode=mode)


@app.get("/api/etat")
def etat():
    return jsonify(obtenir_etat_web())


@app.post("/api/demarrer")
def demarrer():
    mode = (request.get_json(silent=True) or {}).get("mode", "facile")
    if mode not in ("facile", "difficile"):
        return jsonify(erreur="Mode invalide."), 400
    if not demarrer_partie(mode):
        return jsonify(erreur="ESP32 non connecté."), 409
    return jsonify(ok=True)


@app.post("/api/rejouer")
def rejouer():
    if not rejouer_partie():
        return jsonify(erreur="Impossible de rejouer."), 409
    return jsonify(ok=True)


@app.post("/api/simuler")
def simuler():
    if not simuler_niveau():
        return jsonify(erreur="Démarrez une partie avec l’ESP32 connecté."), 409
    return jsonify(ok=True)


@app.post("/api/simuler-precedent")
def simuler_precedent():
    if not simuler_niveau_precedent():
        return jsonify(erreur="Impossible de revenir au niveau précédent."), 409
    return jsonify(ok=True)


@app.post("/api/quitter")
def quitter():
    quitter_partie()
    return jsonify(ok=True)


if __name__ == "__main__":
    Thread(
        target=lambda: asyncio.run(communiquer_avec_esp32()), daemon=True
    ).start()
    app.run(host="0.0.0.0", port=5000, debug=False)