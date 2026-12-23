/**
 * Spielt eine ganze Aufnahme mit dem Kern der Waage gegen ein laufendes
 * Styr (docs/schnittstelle.md › Aufnehmen): Seiten, Tara, Rückgängig,
 * Suche, zwei Geräte zugleich, Drücken im falschen Moment und Nachkochen.
 * Dauert etwa 60 s.
 *
 *   cmake --build firmware/pc/build --config Release --target waage_leitung
 *   STYR_ADRESSE=http://127.0.0.1:5176 STYR_CODE=ABCDE-FGH23 node firmware/werkzeuge/aufnahme-pruefen.mjs
 *
 * Statt STYR_CODE geht STYR_SCHLUESSEL einer schon gekoppelten Waage. Nur
 * gegen Testdaten laufen lassen: Es legt ein Rezept an.
 */
import { spawn } from 'node:child_process';
import { readFileSync, existsSync } from 'node:fs';
import { randomBytes } from 'node:crypto';
import { createInterface } from 'node:readline';
import { fileURLToPath } from 'node:url';

const ADRESSE = (process.env.STYR_ADRESSE ?? 'http://127.0.0.1:5176').replace(/\/$/, '');
const hier = (p) => fileURLToPath(new URL(p, import.meta.url));
const programm = [hier('../pc/build/Release/waage_leitung.exe'), hier('../pc/build/waage_leitung')].find(existsSync);
if (!programm) throw new Error('waage_leitung fehlt, erst bauen.');

/** Die Nummern aus den Aufzählungen in kern/ablauf.h. */
const kopf = readFileSync(hier('../kern/ablauf.h'), 'utf8').replace(/\/\*[\s\S]*?\*\//g, '');
const aufzaehlung = (ende) => {
	const namen = new RegExp(`typedef enum \\{([^}]*)\\} ${ende};`).exec(kopf)[1];
	return Object.fromEntries(namen.split(',').map((x) => x.trim()).filter(Boolean).map((n, i) => [n, i]));
};
const EINGABE = aufzaehlung('eingabe_t');
const SEITE = Object.fromEntries(Object.entries(aufzaehlung('seite_t')).map(([n, i]) => [i, n.replace('SEITE_', '')]));

const warten = (ms) => new Promise((r) => setTimeout(r, ms));

/* --- Styr -------------------------------------------------------------- */

let schluessel = process.env.STYR_SCHLUESSEL;
if (!schluessel) {
	const a = await fetch(`${ADRESSE}/waage/v1/koppeln`, {
		method: 'POST',
		headers: { 'content-type': 'application/json' },
		body: JSON.stringify({ code: (process.env.STYR_CODE ?? '').replace('-', ''), fassung: '1.0.0', geraet: 'a1b2c3d4e5f6', platine: 'testboard' })
	});
	const r = await a.json();
	if (!a.ok) throw new Error(`Koppeln: ${a.status} ${r.fehler}`);
	schluessel = r.schluessel;
}
const auth = { authorization: `Bearer ${schluessel}` };
async function melden(koerper) {
	const a = await fetch(`${ADRESSE}/waage/v1/melden`, { method: 'POST', headers: { ...auth, 'content-type': 'application/json' }, body: koerper });
	return { status: a.status, text: await a.text() };
}

/* --- Die Waage ----------------------------------------------------------- */

const kern = spawn(programm, [String(randomBytes(4).readUInt32LE())], { stdio: ['pipe', 'pipe', 'inherit'] });
const sage = (z) => kern.stdin.write(z + '\n');
let sicht_wartet = [];
let letzter = null; // der letzte Stand, roh
let groesster = 0;
let kette = Promise.resolve();
const gemeldet = [];
let gewichte = 0; // mit tara_nr
createInterface({ input: kern.stdout }).on('line', (z) => {
	const [was, ...r] = z.split(' ');
	const rest = r.join(' ');
	if (was === 'sicht') {
		const [seite, g, knopf, hinweis, schritt] = rest.split('|');
		sicht_wartet.shift()?.({ seite: SEITE[seite], g: Number(g), knopf, hinweis, schritt: Number(schritt) });
	} else if (was === 'fehler') {
		befund(false, rest);
	} else if (was === 'gewicht' || was === 'melden') {
		// Wie post_aufgabe() auf dem Gerät: eins nach dem anderen.
		kette = kette.then(async () => {
			const a = await melden(rest);
			if (was === 'gewicht') {
				if (JSON.parse(rest).tara_nr !== undefined) gewichte++;
				befund(a.status === 200, `${rest}: ${a.status} ${a.text}`);
				return;
			}
			const m = JSON.parse(rest);
			if (m.art !== 'zustand') gemeldet.push(m);
			sage(`antwort ${a.status} ${a.text}`);
		});
	} else if (was === 'suchen') {
		void fetch(ADRESSE + rest, { headers: auth }).then(async (a) => sage(`namen ${a.ok ? 1 : 0} ${await a.text()}`));
	}
});
const sicht = () => new Promise((r) => (sicht_wartet.push(r), sage('sicht')));

const steuerung = new AbortController();
async function kanal() {
	const a = await fetch(`${ADRESSE}/waage/v1/live`, { headers: { ...auth, accept: 'text/event-stream' }, signal: steuerung.signal });
	if (!a.ok) throw new Error(`Kanal: ${a.status}`);
	sage('kanal 1');
	let puffer = '';
	const lesen = new TextDecoder();
	for await (const stueck of a.body) {
		puffer += lesen.decode(stueck, { stream: true });
		let ende;
		while ((ende = puffer.indexOf('\n\n')) >= 0) {
			const daten = /^data: (.*)$/m.exec(puffer.slice(0, ende))?.[1];
			puffer = puffer.slice(ende + 2);
			if (!daten) continue;
			letzter = JSON.parse(daten);
			groesster = Math.max(groesster, Buffer.byteLength(daten));
			sage(`stand ${daten}`);
		}
	}
}

let uhr = Date.now();
const takt = setInterval(() => {
	const ms = Math.floor((Date.now() - uhr) / 25) * 25;
	if (ms > 0) sage(`zeit ${ms}`);
	uhr += ms;
}, 50);

/* --- Prüfen ---------------------------------------------------------------- */

let fehler = 0;
let schritt = '';
function befund(gut, text) {
	if (gut) return;
	fehler++;
	console.log(`  FEHLER bei „${schritt}“: ${text}`);
}
/** Wartet, bis die Waage diese Seite zeigt (höchstens 4 s), und prüft dann den Rest. */
async function erwarte(was, seite, rest = {}) {
	schritt = was;
	let s;
	for (let i = 0; i < 80; i++) {
		s = await sicht();
		if (s.seite === seite && Object.entries(rest).every(([k, v]) => (typeof v === 'number' && k === 'g' ? Math.abs(s[k] - v) <= 1 : s[k] === v))) break;
		await warten(50);
	}
	console.log(`${was}: ${s.seite} ${s.g} g ${s.knopf ? `[${s.knopf}] ` : ''}${s.hinweis}`);
	befund(s.seite === seite, `Seite ${s.seite} statt ${seite}`);
	for (const [k, v] of Object.entries(rest)) befund(k === 'g' ? Math.abs(s.g - v) <= 1 : s[k] === v, `${k} ist ${s[k]}, soll ${v}`);
	await warten(450); // so lange gilt ein Druck noch der Seite davor
	return s;
}
/** Wartet höchstens 3 s, bis der gefüllte Knopf etwas anderes nennt. */
async function knopf_wechselt(knopf) {
	for (let i = 0; i < 300; i++) {
		const s = await sicht();
		if (s.knopf !== knopf) return s.knopf;
		await warten(10);
	}
	return null;
}
const tun = (e, wert = 0, text = '') => sage(`eingabe ${EINGABE[`EINGABE_${e}`]} ${wert} ${text}`.trimEnd());
const legen = (g) => sage(`last ${g}`);
const aufnahme = () => letzter?.aufnahme;
/** Ein anderes Gerät handelt an derselben Aufnahme. */
const anderswo = (art, felder = {}) =>
	melden(JSON.stringify({ art: `aufnahme_${art}`, id: randomBytes(8).toString('hex'), aufnahme: aufnahme().id, ...felder }));

const lauf = kanal().catch((f) => steuerung.signal.aborted || (befund(false, String(f)), process.exit(1)));
await warten(1500);
if (aufnahme()) await anderswo('verwerfen');

await erwarte('Start', 'WIEGEN');
const AUFNEHMEN = readFileSync(hier('../kern/funktionen.h'), 'utf8').replace(/\/\*[\s\S]*?\*\//g, '').match(/AKTION_KEINE[^}]*/)[0].split(',').findIndex((x) => x.trim() === 'AKTION_AUFNEHMEN');
tun('AKTION', AUFNEHMEN);
await erwarte('Aufnehmen begonnen', 'AUFNAHME_BEREIT', { g: 0 });
tun('KNOPF');
await erwarte('leer beendet: verworfen', 'WIEGEN');
befund(!aufnahme() && gemeldet.at(-1).nur_leer === true, 'die leere Aufnahme steht noch da');
tun('AKTION', AUFNEHMEN);
await erwarte('noch einmal begonnen', 'AUFNAHME_BEREIT', { g: 0 });

legen(503);
await erwarte('503 g liegen', 'AUFNAHME_WAS', { g: 503, schritt: 1 });
tun('AUF_A');
await erwarte('Andere', 'AUFNAHME_NAMEN');
tun('ZEILE', Math.max(0, aufnahme().vorschlaege.length - 3)); // Eingeben
await erwarte('Eingeben', 'AUFNAHME_EINGEBEN');
for (const t of ['h', 'ha', 'hac', 'hack']) {
	tun('AUF_SUCHE', 0, t);
	await warten(80);
}
await warten(900);
tun('TEXT', 0, 'Hackfleisch');
await erwarte('Hackfleisch genommen, tariert', 'AUFNAHME_VERB', { g: 0 });
befund(aufnahme().zutaten[0]?.name === 'Hackfleisch' && aufnahme().zutaten[0]?.menge === 503, `Zutat ${JSON.stringify(aufnahme().zutaten)}`);
tun('AUF_ZURUECK');
await erwarte('Rückgängig: das Gewicht steht wieder da', 'AUFNAHME_WAS', { g: 503 });
tun('AUF_A');
await erwarte('noch einmal Andere', 'AUFNAHME_NAMEN');
tun('ZEILE', Math.max(0, aufnahme().vorschlaege.length - 3));
await erwarte('Eingeben', 'AUFNAHME_EINGEBEN');
tun('TEXT', 0, 'Hackfleisch');
await erwarte('wieder genommen', 'AUFNAHME_VERB', { g: 0 });
tun('ZEILE', aufnahme().verben.indexOf('Anbraten'));
await erwarte('Anbraten läuft', 'AUFNAHME_UHR');
befund(aufnahme().schritt.verb === 'Anbraten', `Verb ${aufnahme().schritt.verb}`);

tun('AUF_A');
await erwarte('Zutat dazu, ohne Waage', 'AUFNAHME_NAMEN');
tun('ZEILE', 0);
await erwarte('Menge', 'AUFNAHME_ZUTAT');
tun('DREHEN', 2);
tun('WEITER');
await erwarte('1,5 EL eingetragen', 'AUFNAHME_UHR');
befund(aufnahme().zutaten[1]?.menge === 1.5 && aufnahme().zutaten[1]?.einheit === 'EL', `Zutat ${JSON.stringify(aufnahme().zutaten[1])}`);
tun('KNOPF');
await erwarte('Schritt fertig', 'AUFNAHME_BEREIT', { schritt: 2 });

legen(503 + 788);
await erwarte('788 g liegen', 'AUFNAHME_WAS', { g: 788 });
await anderswo('wiegen', { g: 788, name: 'Tomaten', tara_nr: aufnahme().tara.nr });
await erwarte('das Telefon war schneller', 'AUFNAHME_VERB', { g: 0 });
tun('ZEILE', aufnahme().verben.indexOf('Köcheln'));
await erwarte('Köcheln läuft allein', 'AUFNAHME_UHR', { schritt: 3 });
await anderswo('wiegen', { g: 250, name: 'Reis', tara_nr: aufnahme().tara.nr });
await erwarte('eine andere Waage hat gewogen', 'AUFNAHME_VERB', { g: 0 });
befund(aufnahme().nebenbei.length === 1, `nebenbei ${JSON.stringify(aufnahme().nebenbei)}`);
legen(0);
await erwarte('Schüssel herunter: neue Null', 'AUFNAHME_VERB', { g: 0 });
tun('AUF_ZURUECK');
await erwarte('Reis zurückgenommen, hier bleibt null', 'AUFNAHME_UHR', { g: 0 });
await erwarte('', 'AUFNAHME_UHR');
tun('AUF_B');
await erwarte('Weiter', 'AUFNAHME_VERB');
tun('ZEILE', aufnahme().verben.indexOf('Schneiden'));
await erwarte('Schneiden daneben', 'AUFNAHME_UHR');
tun('KNOPF');
await erwarte('Schneiden fertig', 'AUFNAHME_BEREIT');
tun('AUF_LINKS');
await erwarte('Köcheln fertig?', 'AUFNAHME_FRAGE');
tun('KNOPF');
await erwarte('Köcheln fertig', 'AUFNAHME_BEREIT');
befund(aufnahme().nebenbei.length === 0, 'Köcheln läuft noch');

/* Styr schickt neue Vorschläge, sobald sich etwas ändert, hier weil am
 * Telefon jemand den ersten nimmt. Wer in dem Moment drückt, meint den
 * Namen, der bis eben im Knopf stand, und "Andere" bleibt "Andere". */
for (let i = 0; i < 6; i++) {
	const spaet = i * 70;
	legen(200);
	await erwarte('200 g liegen', 'AUFNAHME_WAS', { g: 200 });
	const { knopf } = await sicht();
	await anderswo('zutat', { name: knopf });
	const neu = await knopf_wechselt(knopf);
	befund(neu !== null, `nach „${knopf}“ kamen keine neuen Vorschläge`);
	await warten(spaet);
	const n = gemeldet.length;
	if (i % 3 === 2) {
		tun('AUF_A');
		await erwarte(`Andere, ${spaet} ms nach dem Wechsel`, 'AUFNAHME_NAMEN');
		tun('SCHLIESSEN');
	} else {
		tun('KNOPF');
		for (let k = 0; k < 80 && gemeldet.length === n; k++) await warten(50);
		const m = gemeldet[n];
		await erwarte(`„${knopf}“ gedrückt, ${spaet} ms nachdem „${neu}“ dastand: ${m?.name}`, 'AUFNAHME_VERB', { g: 0 });
		befund(m?.art === 'aufnahme_wiegen' && m.name === knopf, `gemeldet ${JSON.stringify(m)}`);
		tun('AUF_ZURUECK');
	}
	await erwarte('zurück', 'AUFNAHME_WAS', { g: 200 });
	tun('AUF_ZURUECK');
	legen(0);
	await erwarte('leer', 'AUFNAHME_BEREIT', { g: 0 });
}

/* Waage und Telefon bestätigen dasselbe Gewicht im selben Moment. */
legen(300);
await erwarte('300 g liegen', 'AUFNAHME_WAS', { g: 300 });
{
	const { knopf } = await sicht();
	tun('KNOPF');
	await anderswo('wiegen', { g: 300, name: knopf, tara_nr: aufnahme().tara.nr });
	await erwarte('beide zugleich bestätigt', 'AUFNAHME_VERB', { g: 0 });
	const da = aufnahme().zutaten.filter((z) => z.name === knopf);
	befund(da.length === 1 && da[0].menge === 300, `300 g stehen im Rezept als ${JSON.stringify(da)}`);
	tun('AUF_ZURUECK');
	await erwarte('zurück', 'AUFNAHME_WAS', { g: 300 });
	legen(0);
	await erwarte('leer', 'AUFNAHME_BEREIT', { g: 0 });
}

const falsch = JSON.stringify({ art: 'aufnahme_schritt_fertig', id: randomBytes(8).toString('hex'), aufnahme: '00000000-0000-4000-8000-000000000000' });
befund((await melden(falsch)).status === 409, 'fremde Aufnahme bekommt kein 409');
const nicht_leer = await anderswo('verwerfen', { nur_leer: true });
befund(nicht_leer.status === 409, `nur_leer verwirft trotz Zutaten: ${nicht_leer.status}`);
tun('KNOPF');
await erwarte('Beenden', 'AUFNAHME_DURCHSEHEN');
console.log(`  Titel „${aufnahme().titel}“, Zutaten im Stand: ${aufnahme().zutaten.length}`);
const entwurf = aufnahme().rezept;
tun('KNOPF');
await erwarte('Alles runden', 'WIEGEN');
befund(!aufnahme(), 'die Aufnahme steht noch im Stand');

schritt = 'Entdecken';
const r = await (await fetch(`${ADRESSE}/waage/v1/rezept/${entwurf}`, { headers: auth })).json();
console.log(`Das Rezept: ${r.titel}, ${r.zutaten?.map((z) => `${z.menge ?? ''} ${z.name}`).join(', ')}`);
befund(r.zutaten?.some((z) => z.name === 'Hackfleisch' && z.menge === '500 g'), 'Hackfleisch ist nicht auf 500 g gerundet');

await kette;
await melden(JSON.stringify({ art: 'aufnahme_beginnen', id: randomBytes(8).toString('hex'), rezept: entwurf }));
await erwarte('Nachkochen, am Telefon begonnen', 'AUFNAHME_UHR');
befund(aufnahme().art === 'nachkochen', aufnahme().art);
legen(480);
await erwarte('480 g liegen', 'AUFNAHME_WAS', { g: 480, knopf: 'Hackfleisch' });
tun('KNOPF');
await erwarte('genommen', 'AUFNAHME_UHR', { g: 0 });
tun('KNOPF_LANG');
await erwarte('Menü', 'AUFNAHME_MENUE');
tun('ZEILE', 0);
await erwarte('Beenden', 'AUFNAHME_VERGLICHEN');
console.log(`  ${aufnahme().anders} anders`);
tun('KNOPF');
await erwarte('Fertig, weiter am Telefon', 'WIEGEN');
await anderswo('verwerfen');

console.log(`\nGrößter Stand ${groesster} Byte. Meldungen: ${gemeldet.map((m) => m.art.replace('aufnahme_', '')).join(', ')}`);
clearInterval(takt);
steuerung.abort();
await lauf;
kern.stdin.end();
befund(gewichte > 0, 'kein gewicht trug tara_nr');
console.log(fehler ? `${fehler} Fehler` : 'Alles wie erwartet.');
process.exit(fehler ? 1 : 0);
