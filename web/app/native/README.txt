LIVEnPERF Companion - the native app (iOS now; Android later, same folder)

What it is: the web app of docs/app, unchanged, inside a Capacitor shell, plus one native file:
ios/App/App/LnpMidiPlugin.swift, the USB MIDI module (CoreMIDI) with the contract of ../NATIVE.txt. Nothing else is
native. The emulator (GPLv3) is never inside the app.

Build it (a Mac with Xcode 16 or newer, Node 24 or newer):
  cd web/app/native
  npm install
  sh build.sh                          copies docs/app (as published) into the iOS project
  open ios/App/App.xcodeproj           Xcode: target App > Signing & Capabilities > Team, then Run on the iPhone

Without paying (a free Apple ID): Xcode > Settings > Accounts > add the Apple ID; Team = "(Personal Team)". The app
runs on that iPhone for 7 days, then Run again from Xcode. iPhone: Settings > Privacy & Security > Developer Mode on,
and Settings > General > VPN & Device Management > trust the developer, the first time.

TestFlight (the Apple Developer Program, US$99 a year), with no Mac needed:
  1. App Store Connect > Apps > + New App: iOS, name "LIVEnPERF" (or another free name), bundle ID
     cl.aramar.livenperf.companion (register it first under Certificates, Identifiers & Profiles > Identifiers if
     it is not offered), SKU any.
  2. App Store Connect > Users and Access > Integrations > App Store Connect API > + key, role Admin (needed for the
     signing certificate the build makes). Download the .p8 file (only once). Note its Key ID and the Issuer ID.
  3. The repository on GitHub > Settings > Secrets and variables > Actions > New repository secret, four times:
     ASC_KEY_ID, ASC_ISSUER_ID, ASC_KEY_P8 (open the .p8 in a text editor and paste all of it), APPLE_TEAM_ID (the
     Team ID shown in developer.apple.com > Account > Membership details).
  4. GitHub > Actions > ios > Run workflow, branch with the version to send, tick "testflight". About 15 minutes;
     the build then appears in App Store Connect > TestFlight (Apple checks it some minutes more).
  5. TestFlight > Internal Testing > add yourself; on the iPhone install the TestFlight app and accept.
The build number is the workflow's run number; the version is MARKETING_VERSION in the Xcode project.

Checked automatically: every push that touches this folder builds the app for the simulator on GitHub's Macs
(.github/workflows/ios.yml). The MIDI conversion (js/midi/ump.js) and the module's contract are tested in
web/app/test/app.mjs. Not checkable without an iPhone and an FM-1: the real USB connection (first test of Jim's).
