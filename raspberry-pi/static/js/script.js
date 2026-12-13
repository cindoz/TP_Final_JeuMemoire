const icones = { GAUCHE: '←', DROITE: '→', HAUT: '↑', BAS: '↓', TOUCHER: '✋', SON: '👏', APPUI: '●' };
const el = id => document.getElementById(id);
const mode = document.body.dataset.mode;
let enCours = false;

async function actualiser() {
  if (enCours) return;
  enCours = true;
  try {
    const r = await fetch('/api/etat', { cache: 'no-store' });
    if (!r.ok) throw Error('Serveur indisponible');
    const e = await r.json();
    for (const n of ['score', 'vies', 'niveau', 'chances', 'message']) el(n).textContent = e[n];
    el('connexion').textContent = e.connecte ? 'ESP32 connecte' : 'ESP32 deconnecte';
    el('connexion').classList.toggle('online', e.connecte);
    el('derniere').textContent = (icones[e.derniere_action] || '') + ' ' + e.derniere_action;
    el('instruction').textContent = e.phase === 'REPRODUCTION'
      ? (mode === 'difficile' ? 'Utilisez le joystick, le toucher et les sons.' : 'Utilisez le joystick et le toucher.') + ' Reessayez le geste en cas d erreur.' : '';
    el('chrono').textContent = e.phase === 'MEMORISATION' ? Math.ceil(e.temps_restant) + ' s' : '';
    el('progression').style.width = e.phase === 'MEMORISATION' ? 100 * e.temps_restant / e.temps_memorisation + '%' : '0%';
    el('sequence').replaceChildren();
    for (let i = 0; i < e.longueur_sequence; i++) {
      const c = document.createElement('div');
      c.className = 'action';
      if (e.phase === 'MEMORISATION') c.textContent = icones[e.sequence[i]];
      else if (i < e.reponses.length) { c.textContent = icones[e.reponses[i]] + ' OK'; c.classList.add('correct'); }
      else { c.textContent = '?'; if (i === e.reponses.length && e.phase === 'REPRODUCTION') c.classList.add('active'); }
      el('sequence').append(c);
    }
    el('demarrer').disabled = !e.connecte;
    el('demarrer').textContent = e.phase === 'ATTENTE' ? 'Commencer' : 'Reinitialiser';
  } catch (err) {
    el('connexion').textContent = 'Serveur indisponible';
    el('demarrer').disabled = true;
  } finally { enCours = false; }
}

async function commande(route) {
  el('erreur').textContent = '';
  try {
    const r = await fetch(route, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ mode }) });
    const e = await r.json();
    if (!r.ok) throw Error(e.erreur);
    await actualiser();
    return true;
  } catch (err) { el('erreur').textContent = err.message; return false; }
}

el('demarrer').onclick = () => commande('/api/demarrer');
el('quitter').onclick = async () => { if (await commande('/api/quitter')) location.href = '/'; };
el('retour').onclick = async e => { e.preventDefault(); if (await commande('/api/quitter')) location.href = '/'; };
actualiser();
setInterval(actualiser, 250);
