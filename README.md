# Flåklypa Grand Prix (2000) og Gullutgaven (2002)

Flåklypa Native er en uoffisiell port av det norske PC-spillet Flåklypa Grand Prix (2000) og Gullutgaven (2002).
Spillet kjører direkte på Windows, macOS, Linux og Android uten emulator.

## [Last ned nyeste versjon](https://github.com/Medpus/flaklypa-native/releases/latest)

Du trenger egne norske spillfiler fra den vanlige utgaven fra 2000 eller begge CD-ene i Gullutgaven fra 2002.
Spillfilene følger ikke med. Steam-utgaven støttes ikke.

1. Last ned programmet for ditt operativsystem, pakk det ut og åpne Flåklypa.
2. Dra inn mappa med spillfilene, et arkiv (RAR, ZIP eller 7z) eller CD-filene (MDF/MDS, ISO eller BIN/CUE).
   Har du fysiske CD-er, velger du «Les fra CD».
3. Velg «Spill» og opprett en spiller.

Programmet kjenner igjen utgaven. Neste gang holder det å velge «Spill».
Du kan bytte utgave via «Spillfiler…». Hver utgave har egne lagrede spill.

## Android (telefon og nettbrett)

Appen kjører på telefoner og nettbrett med Android 5 eller nyere. Spillfilene følger ikke med, så du velger dem etter installasjonen.

1. Kopier CD-filene, et arkiv eller et installert spill til telefonen eller nettbrettet, for eksempel med USB-kabel.
   Legg dem i en egen mappe. Android gir ikke apper tilgang til selve Nedlastinger-mappa.
2. Installer APK-filen og åpne Flåklypa.
3. Trykk på «Velg mappe…» eller «Velg filer…» og velg spillfilene. De kopieres inn i appen, så originalene kan slettes etterpå.

Du peker og drar med én finger. Holder du én finger på skjermen og trykker med en annen, sendes høyreklikk på stedet til den første fingeren. Tilbakeknappen fungerer som ESC. Du kan også koble til tastatur og mus.

Skjermknapper gir tilgang til taster og høyreklikk der scenen trenger det:

- I rommene hopper «HOPP» over samtaler og scener, og «NAVIGER» åpner navigeringsvinduet.
- I spill med høyreklikk på objekter (puslespill, rørlegging, gjerdespill og aktivitetsverkstedet) slår «H.KLIKK» på høyreklikk for neste trykk.
- Spill som styres med tastatur får piltaster og handlingsknapper på skjermen.
- «FLYTT» setter spillet på pause så du kan dra knappene dit du vil ha dem. Avslutt med «FERDIG», eller bruk «NULLSTILL» for standardplassering.
- «SKJUL» skjuler knappene, og «VIS» henter dem tilbake.

### Bygge APK-en

Du trenger JDK 17 og Android SDK med Android 35, NDK og CMake 3.28 eller nyere.

```sh
export JAVA_HOME=/sti/til/jdk-17 ANDROID_HOME=~/Android/Sdk
cd android
./gradlew assembleRelease
adb install -r app/build/outputs/apk/release/app-release.apk
```

`-Pabis=arm64-v8a` bygger bare for 64-bits ARM-enheter og går raskere.
Uten `android/keystore.properties` (med `storeFile`, `storePassword`, `keyAlias` og `keyPassword`) signeres APK-en med lokal feilsøkingsnøkkel.

## Rettigheter og ansvar

Dette er et uavhengig fanprosjekt uten tilknytning til rettighetshaverne. Bruk bare egne spillfiler du har rett til å bruke.
Programmet leveres uten garanti og brukes på eget ansvar så langt loven tillater det.

*Flaklypa Grand Prix (The Pinchcliffe Grand Prix) runs natively on Windows, macOS, Linux and Android.
Requires your own files from the Norwegian original (2000) or Gold Edition (2002).*
