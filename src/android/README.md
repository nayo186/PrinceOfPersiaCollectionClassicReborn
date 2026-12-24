# android/

Only for Android, where an app is one program: `androidMain.cpp` is its
entry. It puts the translations of the app's package into the app's folder,
then runs the launcher and the game chosen in it, one after the other
(the launcher again when the game asks to go back to it). The launcher and
each game keep their own `main`, renamed on Android (`launcher/launcherMain.h`).

The Android project itself (Gradle, the Java activity, the icons) is in
`android/` at the top of the repository.
