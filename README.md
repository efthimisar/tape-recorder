# Tape Recorder (HobbyAudio)

Plugin εφέ για το master insert του Unify 2: πάντα armed, ξεκινά να γράφει με τον πρώτο ήχο πάνω από -40 dBFS
(με 0,5 s pre-roll), WAV 24-bit στερεοφωνικό στη συχνότητα του host, μέγιστο take 12 λεπτά (TAPE FULL).
Ο ήχος περνά αναλλοίωτος. Ένα κουμπί: stop / νέο take. Κουμπί φακέλου κάτω δεξιά για τον φάκελο αποθήκευσης.

## Build (macOS)
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
Ή push στο GitHub και κατέβασε το artifact από το Actions (`.github/workflows/build.yml`).

## Δομή
- `Source/RecorderEngine.*` μηχανή εγγραφής (ανεξάρτητη από GUI, με δοκιμές στο `Tests/EngineTest.cpp`)
- `Source/TapeView.*` όλο το γραφικό, `Source/PluginEditor.h` λεπτό περιτύλιγμα
- `Source/PluginProcessor.*` plugin, `Source/HobbyStyle.*` κοινό στυλ
