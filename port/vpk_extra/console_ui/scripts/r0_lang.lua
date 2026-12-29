
if r0cs and not r0cs.T then
local col = { [1] = 1, [2] = 2, [3] = 3, [4] = 4 }
local text = {
  ["Language"] = { "Idioma", "Lingua", "Langue", "Sprache" },
  ["The menu restarts in the new language."] = { "El men\250 se reiniciar\225 en el nuevo idioma.", "Il menu si riavvia nella nuova lingua.", "Le menu red\233marre dans la nouvelle langue.", "Das Men\252 startet in der neuen Sprache neu." },
  ["Voices stay English."] = { "Las voces siguen en ingl\233s.", "Le voci restano in inglese.", "Les voix restent en anglais.", "Die Stimmen bleiben englisch." },
  ["Menu background"] = { "Fondo del men\250", "Sfondo del menu", "Fond du menu", "Men\252hintergrund" },
  ["Still image"] = { "Imagen fija", "Immagine fissa", "Image fixe", "Standbild" },
  ["PC movies"] = { "V\237deos de PC", "Filmati PC", "Vid\233os PC", "PC-Videos" },
  ["Console"] = { "Consola", "Console", "Console", "Konsole" },
  ["Unit"] = { "Unidad", "Unit\224", "Unit\233", "Einheit" },
  ["Command Post"] = { "Puesto de mando", "Posto di comando", "Poste de commandement", "Kommandoposten" },
  ["Change side"] = { "Cambiar de bando", "Cambia fazione", "Changer de camp", "Seite wechseln" },
  ["Controls For"] = { "Controles para", "Comandi per", "Commandes pour", "Steuerung f\252r" },
  ["Gyro Aim"] = { "Apuntar con giroscopio", "Mira con giroscopio", "Vis\233e au gyroscope", "Zielen mit Gyrosensor" },
  ["Gyro Sensitivity"] = { "Sensibilidad del giroscopio", "Sensibilit\224 giroscopio", "Sensibilit\233 du gyroscope", "Gyrosensor-Empfindl." },
  ["While Zoomed"] = { "Con zoom", "Con zoom", "Avec zoom", "Beim Zoomen" },
  ["Press the new button"] = { "Pulsa el nuevo bot\243n", "Premi il nuovo pulsante", "Appuyez sur la nouvelle touche", "Neue Taste dr\252cken" },
  ["Cross"] = { "Equis", "Croce", "Croix", "Kreuz" },
  ["Circle"] = { "C\237rculo", "Cerchio", "Rond", "Kreis" },
  ["Square"] = { "Cuadrado", "Quadrato", "Carr\233", "Quadrat" },
  ["Triangle"] = { "Tri\225ngulo", "Triangolo", "Triangle", "Dreieck" },
  ["Touch Left"] = { "T\225ctil izquierda", "Touch sinistra", "Tactile gauche", "Touch links" },
  ["Touch Right"] = { "T\225ctil derecha", "Touch destra", "Tactile droite", "Touch rechts" },
  ["Button "] = { "Bot\243n ", "Pulsante ", "Bouton ", "Taste " },
  ["D-Pad "] = { "Cruceta ", "Croce ", "Croix ", "Steuerkreuz " },
  ["Local network games"] = { "Partidas en red local", "Partite in rete locale", "Parties en r\233seau local", "Spiele im lokalen Netzwerk" },
  ["No WiFi connection"] = { "Sin conexi\243n Wi-Fi", "Nessuna connessione Wi-Fi", "Pas de connexion Wi-Fi", "Keine WLAN-Verbindung" },
  ["Network: Local"] = { "Red: local", "Rete: locale", "R\233seau : local", "Netzwerk: Lokal" },
  ["Network: Online"] = { "Red: en l\237nea", "Rete: online", "R\233seau : en ligne", "Netzwerk: Online" },
  ["Online games"] = { "Partidas en l\237nea", "Partite online", "Parties en ligne", "Online-Spiele" },
  ["Connecting..."] = { "Conectando...", "Connessione...", "Connexion...", "Verbinden..." },
  ["Online play has no server yet"] = { "Sin servidor para jugar en l\237nea", "Nessun server per il gioco online", "Aucun serveur pour jouer en ligne", "Kein Server f\252r Online-Spiele" },
  ["Searching for online games"] = { "Buscando partidas en l\237nea", "Ricerca partite online", "Recherche de parties en ligne", "Suche nach Online-Spielen" },
  ["PC hosts: set the game to LAN, not Internet"] = { "Anfitri\243n en PC: elige LAN, no Internet", "Host su PC: scegli LAN, non Internet", "H\244te sur PC : choisissez LAN, pas Internet", "PC-Hosts: LAN statt Internet w\228hlen" },
  ["Join by IP"] = { "Unirse por IP", "Unisciti tramite IP", "Rejoindre par IP", "\220ber IP beitreten" },
  ["Searching for games on your network"] = { "Buscando partidas en tu red", "Ricerca partite nella tua rete", "Recherche de parties sur votre r\233seau", "Suche nach Spielen im Netzwerk" },
  [" and at "] = { " y en ", " e su ", " et sur ", " und bei " },
  ["Host address (empty = local network only)"] = { "Direcci\243n del anfitri\243n (vac\237o = solo red local)", "Indirizzo host (vuoto = solo rete locale)", "Adresse de l'h\244te (vide = r\233seau local)", "Host-Adresse (leer = nur lokales Netzwerk)" },
}
function r0cs.lang()
  if not R0_LangInfo then return 0 end
  local mask, active = R0_LangInfo()
  return active
end
function r0cs.T(s, id)
  local t, c = text[s], col[id or r0cs.lang()]
  return t and c and t[c] or s
end

local btn = { "Cross", "Circle", "Square", "Triangle", "L", "R", "Select", "Start", "Touch Left", "Touch Right" }
local pat = {
  [0] = { "Joystick Button (%d+)", "Joystick Hat 1 " },
  [1] = { "Bot\243n (%d+) del joystick", "Hat 1 del joystick " },
  [2] = { "Joystick pulsante (%d+)", "Pad 1 joystick " },
  [3] = { "Joystick bouton (%d+)", "Joystick hat 1 " },
  [4] = { "Joystick%-Taste (%d+)", "Joystick Hat 1 " },
}
function r0cs.keyname(s)
  local p = pat[r0cs.lang()] or pat[0]
  s = string.gsub(s, p[1], function(n) local b = btn[tonumber(n)]; return b and r0cs.T(b) or (r0cs.T("Button ") .. n) end)
  s = string.gsub(s, p[2], r0cs.T("D-Pad "))
  return s
end

function r0cs.titlecase(s)
  if string.find(s, "[%l\223-\255]") then return nil end
  local function low(t)
    t = string.lower(t)
    return (string.gsub(t, "[\192-\214\216-\222]", function(c) return string.char(string.byte(c) + 32) end))
  end
  local c = r0cs.lang()
  if c == 4 then return (string.gsub(s, "([%a\192-\222])([%w\192-\222']*)", function(a, b) return a .. low(b) end)) end
  return string.sub(s, 1, 1) .. low(string.sub(s, 2))
end

if AddVerticalButtons then
  local old = AddVerticalButtons
  AddVerticalButtons = function(dest, layout)
    if layout and layout == ifs_sideselect_vbutton_layout and col[r0cs.lang()] then
      layout.width, layout.xWidth = 330, 330
    end
    return old(dest, layout)
  end
end
end
