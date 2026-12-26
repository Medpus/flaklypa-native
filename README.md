# Flåklypa Grand Prix (2000) og Gullutgaven (2002)

Flåklypa Native er en dekompilering av Gullutgaven av det norske PC-spillet Flåklypa Grand Prix.
Begge utgavene kjører direkte på Windows, macOS og Linux uten emulator.

## [Last ned nyeste versjon](https://github.com/Medpus/flaklypa-native/releases/latest)

Du trenger egne norske spillfiler fra den vanlige utgaven fra 2000 eller begge CD-ene i Gullutgaven fra 2002.
Spillfilene følger ikke med. Steam-utgaven støttes ikke.

1. Last ned programmet for ditt operativsystem, pakk det ut og åpne Flåklypa.
2. Dra inn mappa med spillfilene, et arkiv (RAR, ZIP eller 7z) eller CD-filene (MDF/MDS, ISO eller BIN/CUE).
   Har du fysiske CD-er, velger du «Les fra CD».
3. Velg «Spill» og opprett en spiller.

Programmet kjenner igjen utgaven. Neste gang holder det å velge «Spill».
Du kan bytte utgave via «Spillfiler…». Hver utgave har egne lagrede spill.

## Android-nettbrett

Appen kjører på nettbrett med Android 5 eller nyere. Den inneholder ingen spillfiler, så du velger dem etter installasjonen.

1. Kopier CD-filene eller et installert spill til nettbrettet, for eksempel med en USB-kabel.
   Legg dem i en egen mappe. Android lar ingen app få tilgang til selve Nedlastinger.
2. Installer APK-filen og åpne Flåklypa.
3. Trykk på «Velg mappe» eller «Velg filer» og velg spillfilene. De kopieres inn i appen, så originalene kan slettes etterpå.

Du peker og drar med fingeren. Et trykk med en finger til samtidig er høyre musetast, og tilbakeknappen er ESC.
Spill som trenger tastatur, får knapper på skjermen. «SKJUL» tar dem bort. Du kan også koble til tastatur, mus eller håndkontroll.

### Bygge APK-en

Du trenger JDK 17 eller nyere og Android SDK med `platforms;android-35`, `build-tools;35.0.0`,
`ndk;28.2.13676358` og `cmake;3.31.6`.

```sh
export JAVA_HOME=~/Android/jdk-17 ANDROID_HOME=~/Android/Sdk
cd android
./gradlew assembleRelease
adb install -r app/build/outputs/apk/release/app-release.apk
```

`-Pabis=arm64-v8a` bygger bare for nyere nettbrett og går raskere.
APK-en signeres med feilsøkingsnøkkelen på maskinen. Skal du dele den med andre, legger du din egen nøkkel i
`android/keystore.properties` med `storeFile`, `storePassword`, `keyAlias` og `keyPassword`.

Takk til Hawkling for arbeidet med å bevare spillet gjennom [Flåklypa Grand Prix Preservation Project](https://github.com/Hawkling/Flaklypa_Grand_Prix_2000-2002_Preservation_Project).

## Rettigheter og ansvar

Dette er et uavhengig fanprosjekt uten tilknytning til rettighetshaverne. Bruk bare egne spillfiler du har rett til å bruke.
Programmet leveres uten garanti og brukes på eget ansvar så langt loven tillater det.

*Flaklypa Grand Prix (The Pinchcliffe Grand Prix) runs natively on Windows, macOS and Linux.
Requires your own files from the Norwegian original (2000) or Gold Edition (2002).*
