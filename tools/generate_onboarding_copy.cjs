// Reuse the approved Study 19 translations; firmware has no browser dependency.
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const root=path.resolve(__dirname,'..'),sketch=path.join(root,'sketches/firmware-study-19');
const read=f=>fs.readFileSync(path.join(sketch,f),'utf8');
const context=vm.createContext({});
vm.runInContext(read('translations.js').split('const languageNames')[0],context);
vm.runInContext(read('onboarding.js').split('Object.assign(uiCopy,lessonCopy')[0],context);
vm.runInContext(read('lessons.js').split('// Physical order')[0],context);
vm.runInContext(read('tuning.js').split('const tuningKeys')[0],context);
vm.runInContext(read('books.js').split('let bookUploadMethod')[0],context);
vm.runInContext(read('storage.js').split('// Browser-only scenarios')[0],context);
const copy=vm.runInContext('Object.assign({},uiCopy,lessonCopy,tuningCopy)',context);
copy.swipeHelpHold=['Hold text to read; release to pause.','Text halten zum Lesen; loslassen pausiert.','Ține textul pentru lectură; eliberează pentru pauză.'];
copy.speedAdvice=['Losing the meaning? Go slower. Feels easy? Try faster. Replay until comfortable.','Verlierst du den Sinn? Langsamer. Fällt es leicht? Schneller. Probiere es in Ruhe.','Pierzi sensul? Mai încet. E ușor? Mai repede. Repetă până te simți confortabil.'];
copy.sdFinishing=['Finishing…','Wird beendet…','Se încheie…'];
copy.sdBusyBody=['The card is still responding. Try the demo, or power off and reseat the card.','Die Karte antwortet noch. Demo testen oder ausschalten und Karte neu einsetzen.','Cardul încă răspunde. Încearcă demo sau oprește Nano și reintrodu cardul.'];
copy.sdSavePending=['Setup save pending','Einrichtung nicht gespeichert','Configurarea nu e salvată'];
copy.sdSaveRetry=['Retrying in the background.','Erneuter Versuch im Hintergrund.','Reîncercăm în fundal.'];
copy.guideSize=['Guide size','Zeichengröße','Mărime ghid'];
copy.textGap=['Text gap','Textabstand','Distanță text'];
copy.touchTest=['Touch test','Touch-Test','Test tactil'];
copy.touchSlide=['Slide across every cell','Über alle Felder streichen','Glisează peste fiecare celulă'];
copy.dictionary=['Dictionary','Wörterbuch','Dicționar'];
copy.dictionaryLesson=['Swipe up while paused, then tap Dictionary. Browse nearby words or search.','Im pausierten Buch nach oben wischen und Wörterbuch wählen. Wörter wechseln oder suchen.','Glisează în sus când lectura e oprită și apasă Dicționar. Schimbă cuvântul sau caută.'];
copy.dictionaryOffline=['Offline English','Englisch offline','Engleză offline'];
copy.dictionaryOfflineBody=['Install over Wi-Fi or copy the pack to SD. More languages are planned.','Per WLAN installieren oder Paket auf SD kopieren. Weitere Sprachen sind geplant.','Instalează prin Wi-Fi sau copiază pachetul pe SD. Plănuim să adăugăm și alte limbi.'];
copy.dictionaryOnline=['Look online','Online suchen','Caută online'];
copy.dictionaryOnlineBody=['Tap Look online for Wiktionary over Wi-Fi. Only the word is sent when you ask.','Online suchen nutzt Wiktionary per WLAN. Das Wort wird nur auf Anfrage gesendet.','Caută online folosește Wiktionary prin Wi-Fi. Cuvântul e trimis doar la cerere.'];
copy.swipeTitle=["Middle button.", "Mittlere Taste.", "Butonul din mijloc."];
copy.swipeBody=["Press the middle button at the top right for speed, brightness and navigation.", "Drücke oben rechts die mittlere Taste für Tempo, Helligkeit und Navigation.", "Apasă butonul din mijloc, sus în dreapta, pentru viteză, luminozitate și navigare."];
copy.swipeAccessible=["Press the middle button for controls", "Mittlere Taste für die Lesesteuerung", "Butonul din mijloc deschide comenzile"];
copy.swipeHelp=["Middle button: speed, brightness and navigation. Tap Menu for all settings.", "Mittlere Taste: Tempo, Helligkeit und Navigation. Menü öffnet alle Einstellungen.", "Butonul din mijloc: viteză, luminozitate și navigare. Meniu deschide toate setările."];
copy.powerHelp=["Open reading controls", "Lesesteuerung öffnen", "Deschide comenzile de lectură"];
copy.dictionaryLesson=["Press the middle button, then tap Dictionary. Browse nearby words or search.", "Drücke die mittlere Taste und wähle Wörterbuch. Wörter wechseln oder suchen.", "Apasă butonul din mijloc, apoi Dicționar. Schimbă cuvântul sau caută."];
copy.guidesUnavailableChunks=["Guides are unavailable in chunk mode. Switch to Word to use them.", "Hilfslinien sind im Gruppenmodus nicht verfügbar. Nutze dafür den Wortmodus.", "Ghidajele nu sunt disponibile în modul grup. Treci la Cuvânt pentru a le folosi."];
copy.displayHint=['Theme & sleep','Farben & Ruhe','Temă și repaus'];
copy.deviceHint=['Language, storage & updates','Sprache, Speicher & Updates','Limbă, stocare și actualizări'];
copy.displayExplain=['Choose your theme, sleep delay and screensaver. Brightness is in quick controls.','Wähle Farben, Ruhezeit und Bildschirmschoner. Helligkeit ist in der Lesesteuerung.','Alege tema, repausul și economizorul. Luminozitatea e în comenzile rapide.'];
copy.deviceExplain=['Change the interface language, check storage and update firmware.','Wähle die Menüsprache, prüfe den Speicher und aktualisiere die Firmware.','Schimbă limba interfeței, verifică stocarea și actualizează firmware-ul.'];
copy.menuLibrary=['Open a book or change its font and language with Book settings. Each book keeps its reading place.','Öffne ein Buch oder ändere Schrift und Sprache in den Bucheinstellungen. Die Lesestelle bleibt gespeichert.','Deschide o carte sau schimbă fontul și limba din setările cărții. Locul lecturii rămâne salvat.'];
copy.shelfBookSettings=['Book settings','Bucheinstellungen','Setările cărții'];
// Brazilian Portuguese lives in its own JSON (key -> text) so the Study 19 sources stay untouched.
const {rev2: ptBrRev2, ...ptBr}=JSON.parse(fs.readFileSync(path.join(__dirname,'onboarding_copy_pt_br.json'),'utf8'));
const missingPtBr=Object.keys(copy).filter(k=>typeof ptBr[k]!=='string'||!ptBr[k].length);
const extraPtBr=Object.keys(ptBr).filter(k=>!(k in copy));
if(missingPtBr.length||extraPtBr.length)throw new Error('pt-BR onboarding copy mismatch; missing: '+missingPtBr.join(',')+' extra: '+extraPtBr.join(','));
for(const k of Object.keys(copy))copy[k]=[...copy[k],ptBr[k]];
// The Rev2 uses PWR for Home. "Leitor" is the tile's name in every launcher locale.
const rev2={
    hardwareHint:['BOOT reads / pauses · PWR opens Home','BOOT liest / pausiert · PWR öffnet den Startbildschirm','BOOT citește / pune pauză · PWR deschide ecranul de pornire'],
    swipeTitle:['Reading controls','Lesesteuerung','Comenzi de lectură'],
    swipeBody:['From Home, tap Leitor, then Controls for speed and brightness. Try it here.','Tippe auf dem Startbildschirm auf Leitor, dann auf Bedienung für Tempo und Helligkeit. Probiere es hier.','Pe ecranul de pornire, atinge Leitor, apoi Comenzi pentru viteză și luminozitate. Încearcă aici.'],
    swipeAccessible:['Open controls on the screen','Steuerung auf dem Display öffnen','Deschide comenzile pe ecran'],
    bootHelp:['In a book, read/pause · Hold to sleep','Im Buch lesen/pausieren · Halten für Ruhe','În carte, citire/pauză · Ține pentru repaus'],
    powerHelp:['Home · Hold to power off','Startbildschirm · Halten zum Ausschalten','Acasă · Ține pentru oprire'],
    swipeHelp:['Press PWR for Home. Tap Leitor, then Controls for speed and brightness.','PWR öffnet den Startbildschirm. Leitor → Bedienung öffnet Tempo und Helligkeit.','PWR deschide ecranul de pornire. Atinge Leitor → Comenzi pentru viteză și luminozitate.'],
    leftThree:['RESET · Left','RESET · Links','RESET · Stânga'],
    middleThree:['PWR · Middle','PWR · Mitte','PWR · Mijloc'],
    rightThree:['BOOT · Right','BOOT · Rechts','BOOT · Dreapta'],
    dictionaryLesson:['From Home, tap Leitor → Controls → Dictionary to browse words or search.','Suche Wörter über den Startbildschirm: Leitor → Bedienung → Wörterbuch.','De pe ecranul de pornire, alege Leitor → Comenzi → Dicționar pentru a căuta cuvinte.'],
};
for(const k of Object.keys(rev2)){
    if(!(k in copy)||!ptBrRev2[k])throw new Error('Missing Rev2 copy: '+k);
    rev2[k].push(ptBrRev2[k]);
}
for(const k of Object.keys(ptBrRev2))if(!(k in rev2))throw new Error('Unknown Rev2 copy: '+k);
const row=(values)=>'    {'+values.map(s=>JSON.stringify(s)).join(', ')+'},';
const rows=Object.keys(copy).map(k=>k in rev2
    ? ['#if defined(RSVP_PWR_OPENS_HOME)',row(rev2[k]),'#else',row(copy[k]),'#endif'].join('\n')
    : row(copy[k])).join('\n');
// RSVP Nano branding; the Pocket Lines mark is retained only as the reading guide.
const keys=Object.keys(copy),name=k=>k[0].toUpperCase()+k.slice(1);
const target=path.join(root,'src/ui/screens');
fs.writeFileSync(path.join(target,'OnboardingCopy.h'),'// Generated by tools/generate_onboarding_copy.cjs\n#pragma once\n#include "ui/Ui.h"\nnamespace screens::modern {\nenum class Copy : uint16_t {\n'+keys.map(k=>'    '+name(k)).join(',\n')+'\n};\nstd::string_view copy(const ui::Context& ui, Copy key);\n}\n');
fs.writeFileSync(path.join(target,'OnboardingCopy.cpp'),'// Generated by tools/generate_onboarding_copy.cjs\n#include "OnboardingCopy.h"\n#ifdef RSVP_BOARD_CONFIG_HEADER\n#include "board/BoardConfig.h"\n#endif\nnamespace screens::modern {\nnamespace {\nconstexpr const char* words[][4] = {\n'+rows+'\n};\n}\nstd::string_view copy(const ui::Context& ui, Copy key) {\n    const auto locale=ui.locale();\n    const size_t language=locale=="de" || locale.starts_with("de-") ? 1 : locale=="ro" || locale.starts_with("ro-") ? 2 : locale=="pt" || locale.starts_with("pt-") ? 3 : 0;\n    return words[static_cast<size_t>(key)][language];\n}\n}\n');
console.log('Generated '+keys.length+' translated copy entries.');
