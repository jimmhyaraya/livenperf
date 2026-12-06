#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only OR MIT
# LIVEnPERF Companion, native shell: takes the web app exactly as published (docs/app, tested and checked by QA) as
# the app's content and copies it into the iOS project. Run after `npm install` (Node 24 or newer):
#   sh web/app/native/build.sh        then open web/app/native/ios/App/App.xcodeproj in Xcode
# The emulator (GPLv3) is never inside the native app: docs/app only opens it in a browser window, a button the
# native build hides.
set -e
cd "$(dirname "$0")"
rm -rf www
cp -R ../../../docs/app www
npx cap sync ios
