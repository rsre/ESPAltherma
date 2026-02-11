#ifndef HA_DISCOVERY_H
#define HA_DISCOVERY_H

#include <PubSubClient.h>

// Convert a label to a slug: lowercase, non-alphanumeric to '_', collapse runs.
// Writes into buf (must be at least bufSize). Returns buf.
inline char *slugify(const char *label, char *buf, size_t bufSize) {
  size_t j = 0;
  bool prevUnderscore = false;
  for (size_t i = 0; label[i] && j < bufSize - 1; i++) {
    char c = label[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
      buf[j++] = c;
      prevUnderscore = false;
    } else if (c >= 'A' && c <= 'Z') {
      buf[j++] = c + 32; // tolower
      prevUnderscore = false;
    } else {
      if (!prevUnderscore && j > 0) {
        buf[j++] = '_';
        prevUnderscore = true;
      }
    }
  }
  // trim trailing underscore
  if (j > 0 && buf[j - 1] == '_') j--;
  buf[j] = '\0';
  return buf;
}

// Returns true if this label should be skipped for discovery.
inline bool shouldSkipLabel(const char *label) {
  if (strcmp(label, "Not in use") == 0) return true;
  if (strcmp(label, "None") == 0) return true;
  if (strcmp(label, "Data Enable/Disable") == 0) return true;
  if (strcmp(label, "NextDataGrid") == 0) return true;
  if (strcmp(label, "In-Out separator") == 0) return true;
  if (strncmp(label, "Override CMD", 12) == 0) return true;
  if (strncmp(label, "Override All Clear", 18) == 0) return true;
  if (label[0] == '*') return true;
  return false;
}

// Case-insensitive substring search.
static bool containsCI(const char *haystack, const char *needle) {
  size_t hLen = strlen(haystack);
  size_t nLen = strlen(needle);
  if (nLen > hLen) return false;
  for (size_t i = 0; i <= hLen - nLen; i++) {
    bool match = true;
    for (size_t j = 0; j < nLen; j++) {
      char a = haystack[i + j];
      char b = needle[j];
      if (a >= 'A' && a <= 'Z') a += 32;
      if (b >= 'A' && b <= 'Z') b += 32;
      if (a != b) { match = false; break; }
    }
    if (match) return true;
  }
  return false;
}

// Publish HA MQTT auto-discovery configs for all labelDefs.
inline void publishHADiscovery(PubSubClient &mqttClient) {
  char slug[80];
  char topic[160];
  char payload[600];
  char uid[100];

  // Shared device JSON fragment
  static const char *deviceJson =
    "\"device\":{\"identifiers\":[\"ESPAltherma\"],\"name\":\"Altherma\",\"manufacturer\":\"Daikin\"}";

  // Track seen slugs to avoid duplicate discovery for labels appearing more than once
  // Use a simple array since we typically have <50 labels
  static char seenSlugs[64][80];
  int seenCount = 0;

  for (auto &&def : labelDefs) {
    const char *label = def.label;

    if (shouldSkipLabel(label)) continue;

    slugify(label, slug, sizeof(slug));

    // Check for duplicate slug
    bool duplicate = false;
    for (int s = 0; s < seenCount; s++) {
      if (strcmp(seenSlugs[s], slug) == 0) {
        duplicate = true;
        break;
      }
    }
    if (duplicate) continue;
    if (seenCount < 64) {
      strlcpy(seenSlugs[seenCount], slug, sizeof(seenSlugs[0]));
      seenCount++;
    }

    snprintf(uid, sizeof(uid), "espaltherma_%s", slug);

    int convid = def.convid;
    int dataType = def.dataType;

    // Classify entity type
    bool isBinary = (convid == 200 || (convid >= 300 && convid <= 307));
    bool isText = (convid == 201 || convid == 203 || convid == 204 ||
                   convid == 217 || convid == 315 || convid == 316);

    const char *haType = "sensor";
    if (isBinary) haType = "binary_sensor";

    // Build discovery topic
    snprintf(topic, sizeof(topic), "homeassistant/%s/espAltherma/%s/config", haType, slug);

    // Build payload
    if (isBinary) {
      // Determine binary device_class
      const char *bdc = "";
      if (containsCI(label, "thermostat") || containsCI(label, "heating") ||
          containsCI(label, "space heat") || containsCI(label, "dhw") ||
          containsCI(label, "boiler")) {
        bdc = ",\"dev_cla\":\"heat\"";
      } else if (containsCI(label, "pump") || containsCI(label, "defrost") ||
                 containsCI(label, "operation") || containsCI(label, "running")) {
        bdc = ",\"dev_cla\":\"running\"";
      } else if (containsCI(label, "system off") || containsCI(label, "power")) {
        bdc = ",\"dev_cla\":\"power\"";
      } else if (containsCI(label, "valve")) {
        bdc = ",\"dev_cla\":\"opening\"";
      }

      snprintf(payload, sizeof(payload),
        "{\"name\":\"%s\",\"uniq_id\":\"%s\","
        "\"stat_t\":\"espaltherma/state/%s\","
        "\"pl_on\":\"ON\",\"pl_off\":\"OFF\","
        "\"avty_t\":\"espaltherma/LWT\",\"pl_avail\":\"Online\",\"pl_not_avail\":\"Offline\","
        "%s%s}",
        label, uid, slug, deviceJson, bdc);

    } else if (isText) {
      snprintf(payload, sizeof(payload),
        "{\"name\":\"%s\",\"uniq_id\":\"%s\","
        "\"stat_t\":\"espaltherma/state/%s\","
        "\"avty_t\":\"espaltherma/LWT\",\"pl_avail\":\"Online\",\"pl_not_avail\":\"Offline\","
        "%s}",
        label, uid, slug, deviceJson);

    } else {
      // Numeric sensor - determine unit_of_meas, dev_cla, stat_cla
      const char *unit = NULL;
      const char *devClass = NULL;
      const char *statClass = "measurement";

      // Check for delta T labels first (before temperature rule)
      if (containsCI(label, "delta t") || containsCI(label, "delta T")) {
        unit = "K";
        devClass = NULL;
      }
      // Check special numeric patterns by label keywords
      else if (containsCI(label, "(A)") || containsCI(label, "current")) {
        unit = "A";
        devClass = "current";
      } else if (containsCI(label, "Voltage") || containsCI(label, "(V)")) {
        unit = "V";
        devClass = "voltage";
      } else if (containsCI(label, "Flow sensor") && containsCI(label, "l/min")) {
        unit = "l/min";
      } else if (containsCI(label, "frequency") && containsCI(label, "rps")) {
        unit = "rps";
        devClass = "frequency";
      } else if (containsCI(label, "Fan") && containsCI(label, "step")) {
        unit = "step";
      } else if (containsCI(label, "Expansion valve") && containsCI(label, "pls")) {
        unit = "pls";
      } else if (containsCI(label, "Water pump signal")) {
        unit = "%";
      } else if (containsCI(label, "COP") || containsCI(label, "BE_COP")) {
        unit = "COP";
      }
      // Temperature: dataType==1 or pressure-to-temp convids (401-406)
      else if (dataType == 1 || (convid >= 401 && convid <= 406)) {
        unit = "\u00b0C";
        devClass = "temperature";
      }
      // Pressure: dataType==2
      else if (dataType == 2) {
        if (containsCI(label, "water pressure")) {
          unit = "bar";
        } else {
          unit = "kgcm2";
        }
        devClass = "pressure";
      }
      // Other numeric (dataType == -1): no specific unit/class unless matched above

      // Build the extra fields string
      char extra[128] = "";
      size_t elen = 0;
      if (unit) {
        elen += snprintf(extra + elen, sizeof(extra) - elen, ",\"unit_of_meas\":\"%s\"", unit);
      }
      if (devClass) {
        elen += snprintf(extra + elen, sizeof(extra) - elen, ",\"dev_cla\":\"%s\"", devClass);
      }
      if (statClass) {
        elen += snprintf(extra + elen, sizeof(extra) - elen, ",\"stat_cla\":\"%s\"", statClass);
      }

      snprintf(payload, sizeof(payload),
        "{\"name\":\"%s\",\"uniq_id\":\"%s\","
        "\"stat_t\":\"espaltherma/state/%s\","
        "\"avty_t\":\"espaltherma/LWT\",\"pl_avail\":\"Online\",\"pl_not_avail\":\"Offline\","
        "%s%s}",
        label, uid, slug, deviceJson, extra);
    }

    mqttClient.publish(topic, payload, true);
    yield(); // let the ESP handle background tasks between publishes
  }
}

#endif // HA_DISCOVERY_H
