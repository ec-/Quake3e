#!/bin/bash

cd `dirname $0`
if [ ! -f Makefile ]; then
	echo "This script must be run from the quake3e build directory"
	exit 1
fi

# This script is to build a Universal 2 binary
# (Apple's term for an x86_64 and aarch64 binary)

echo "Building X86_64 Client/Dedicated Server"
echo "Building AARCH64 Client/Dedicated Server"
echo

if [ "$1" == "" ]; then
	echo "Run script with a 'notarize' flag to perform signing and notarization."
fi

# For parallel make on multicore boxes...
SYSCTL_PATH=`command -v sysctl 2> /dev/null`
if [ -n "$SYSCTL_PATH" ]; then
	NCPU=`sysctl -n hw.ncpu`
else
	# osxcross on linux
	NCPU=`nproc`
fi

# x86_64 client and server
(MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET_X86_64:-10.13}" PLATFORM=darwin ARCH=x86_64 make -j$NCPU USE_RENDERER_DLOPEN=1 USE_VULKAN=1) || exit 1;

echo;echo

# aarch64 client and server
(MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET_ARM64:-11.0}" PLATFORM=darwin ARCH=aarch64 make -j$NCPU USE_RENDERER_DLOPEN=1 USE_VULKAN=1) || exit 1;

echo

# use the following shell script to build a universal 2 application bundle
if [ -d build/release-darwin-universal2 ]; then
	rm -r build/release-darwin-universal2
fi
MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET_X86_64:-10.13}" "./make-macosx-app.sh" release

if [ "$1" == "notarize" ]; then
	# user-specific values
	# specify the actual values in a separate file called make-macosx-values.local

	# ****************************************************************************************
	# identity as specified in Keychain
	SIGNING_IDENTITY="Developer ID Application: Your Name (XXXXXXXXX)"

	ASC_USERNAME="your@apple.id"

	# signing password is app-specific (https://appleid.apple.com/account/manage) and stored in Keychain (as "notarize-app" in this case)
	ASC_PASSWORD="@keychain:notarize-app"

	# Apple Developer Team ID (10-character alphanumeric string)
	ASC_TEAM_ID="XXXXXXXXXX"
	# ****************************************************************************************

	source make-macosx-values.local

	# release build location
	RELEASE_LOCATION="build/release-darwin-universal2"

	# release build name
	RELEASE_BUILD="quake3e.app"

	# Pre-notarized zip file (not what is shipped)
	PRE_NOTARIZED_ZIP="quake3e_prenotarized.zip"

	# Post-notarized zip file (shipped)
	POST_NOTARIZED_ZIP="quake3e_notarized.zip"

	# Optional entitlements file (e.g. com.apple.security.cs.allow-unsigned-executable-memory for QVM JIT)
	ENTITLEMENTS_ARGS=()
	if [ -n "${ENTITLEMENTS_FILE}" ] && [ -f "${ENTITLEMENTS_FILE}" ]; then
		ENTITLEMENTS_ARGS=(--entitlements "${ENTITLEMENTS_FILE}")
	fi

	# sign the resulting app bundle
	echo "signing..."
	codesign --force --options runtime --deep "${ENTITLEMENTS_ARGS[@]}" --sign "${SIGNING_IDENTITY}" "${RELEASE_LOCATION}/${RELEASE_BUILD}" || exit 1

	cd "${RELEASE_LOCATION}" || exit 1

	# create the zip to send to the notarization service
	echo "zipping..."
	ditto -c -k --sequesterRsrc --keepParent "${RELEASE_BUILD}" "${PRE_NOTARIZED_ZIP}" || exit 1

	echo "submitting..."
	xcrun notarytool submit "${PRE_NOTARIZED_ZIP}" \
		--apple-id "${ASC_USERNAME}" \
		--password "${ASC_PASSWORD}" \
		--team-id "${ASC_TEAM_ID}" \
		--wait || exit 1

	xcrun stapler staple "${RELEASE_BUILD}" || exit 1

	echo "notarized"
	echo "zipping notarized..."

	ditto -c -k --sequesterRsrc --keepParent "${RELEASE_BUILD}" "${POST_NOTARIZED_ZIP}" || exit 1

	echo "done. ${POST_NOTARIZED_ZIP} contains notarized ${RELEASE_BUILD} build."
fi
