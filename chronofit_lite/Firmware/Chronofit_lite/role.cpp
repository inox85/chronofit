#include "role.h"
#include "settings.h"

static const char *ROLE_KEY = "dev_role";

DeviceRole roleGet() {
  int v = readIntFromSettings(ROLE_KEY, ROLE_UNSET);
  if (v == ROLE_MAIN || v == ROLE_CELL) return (DeviceRole)v;
  return ROLE_UNSET;
}

void roleSet(DeviceRole role) {
  writeIntToSettings(ROLE_KEY, (int)role);
}

const char *roleName(DeviceRole role) {
  switch (role) {
    case ROLE_MAIN: return "main";
    case ROLE_CELL: return "cell";
    default:        return "unset";
  }
}

String boardSerial() {
  char buf[16];
  snprintf(buf, sizeof(buf), "%012llX", (unsigned long long)ESP.getEfuseMac());
  return String(buf);
}
