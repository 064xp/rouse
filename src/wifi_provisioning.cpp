#include "wifi_provisioning.h"

#include <Preferences.h>

static const char *PREF_NAMESPACE = "wifi";
static const char *PREF_SSID = "ssid";
static const char *PREF_PASSWORD = "password";

bool wifiProvisioningLoad(String &ssid, String &password) {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, true)) {
        return false;
    }
    ssid = prefs.getString(PREF_SSID, "");
    password = prefs.getString(PREF_PASSWORD, "");
    prefs.end();
    return !ssid.isEmpty();
}

bool wifiProvisioningSave(const String &ssid, const String &password) {
    Preferences prefs;
    if (!prefs.begin(PREF_NAMESPACE, false)) {
        return false;
    }
    const bool ok = prefs.putString(PREF_SSID, ssid) > 0 &&
                    prefs.putString(PREF_PASSWORD, password) > 0;
    prefs.end();
    return ok;
}
