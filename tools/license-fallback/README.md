# Fail-Closed License Compatibility SDK

The original source snapshot references a proprietary liblicense.h and
LicenseCli.a, but neither file is present in the repository or on the build
host.

This compatibility SDK exists only so the complete source can be compiled and
link-checked. LicenseInterfaces::Init always returns failure and all licensed
feature gates remain disabled. Binaries linked with this fallback do not start
the protected services.

Install the legitimate SDK as:

- /opt/perfectworld/vendor/licenseclient/vm/liblicense.h
- /opt/perfectworld/vendor/licenseclient/vm/LicenseCli.a

Remove /opt/perfectworld/vendor/licenseclient/vm/FAIL_CLOSED after installing
the legitimate SDK, then perform a clean build.
