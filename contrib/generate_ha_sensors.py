#!/usr/bin/env python3
"""Generate Home Assistant YAML template sensor configs from ESPAltherma header files.

Parses each .h file in include/def/ (top-level, English only), extracts uncommented
LabelDef entries, classifies each into the correct HA entity type, and writes a
YAML file per header into contrib/ha_templates/.

Usage:
    python3 contrib/generate_ha_sensors.py
"""

import os
import re
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(SCRIPT_DIR)
DEF_DIR = os.path.join(PROJECT_ROOT, "include", "def")
OUTPUT_DIR = os.path.join(SCRIPT_DIR, "ha_templates")

# Labels to skip entirely
SKIP_LABELS = {
    "Not in use",
    "None",
    "Data Enable/Disable",
    "NextDataGrid",
    "In-Out separator",
}

SKIP_PREFIXES = ("Override CMD", "Override All Clear", "*")

# Binary sensor convids: 200 (simple ON/OFF), 300-307 (bit extraction)
BINARY_CONVIDS = {200} | set(range(300, 308))

# Text/enum convids
TEXT_CONVIDS = {201, 203, 204, 217, 315, 316}

# Pressure-to-temp conversion convids
PRESSURE_TO_TEMP_CONVIDS = set(range(401, 407))


def slugify(label):
    """Convert a label to a unique_id slug: lowercase, special chars to underscore."""
    s = label.lower()
    s = re.sub(r"[^a-z0-9]+", "_", s)
    s = s.strip("_")
    return f"espaltherma_{s}"


def should_skip(label):
    """Return True if this label should be skipped."""
    if label in SKIP_LABELS:
        return True
    for prefix in SKIP_PREFIXES:
        if label.startswith(prefix):
            return True
    return False


def binary_device_class(label):
    """Determine binary_sensor device_class from label keywords."""
    lower = label.lower()
    if any(kw in lower for kw in ("thermostat", "heating", "space heat", "dhw", "boiler")):
        return "heat"
    if any(kw in lower for kw in ("pump", "defrost", "operation", "running")):
        return "running"
    if any(kw in lower for kw in ("system off", "power")):
        return "power"
    if "valve" in lower:
        return "opening"
    return None


def classify_numeric(label):
    """Classify a numeric sensor (dataType == -1, numeric convid) by label keywords.

    Returns (unit, device_class) or None if no special classification.
    """
    if re.search(r"\(A\)", label) or re.search(r"\bcurrent\b", label, re.IGNORECASE):
        return ("A", "current")
    if re.search(r"\bVoltage\b", label, re.IGNORECASE) or re.search(r"\(V\)", label):
        return ("V", "voltage")
    if re.search(r"\bFlow sensor\b.*\bl/min\b", label, re.IGNORECASE):
        return ("l/min", None)
    if re.search(r"\bfrequency\b.*\brps\b", label, re.IGNORECASE):
        return ("rps", "frequency")
    if re.search(r"\bFan\b.*\bstep\b", label, re.IGNORECASE):
        return ("step", None)
    if re.search(r"\bExpansion valve\b.*\bpls\b", label, re.IGNORECASE):
        return ("pls", None)
    if re.search(r"\bWater pump signal\b", label, re.IGNORECASE):
        return ("%", None)
    if re.search(r"\bdelta\s*T\b", label, re.IGNORECASE):
        return ("K", None)
    if re.search(r"\bCOP\b", label) or re.search(r"\bBE_COP\b", label):
        return ("COP", None)
    return None


def parse_header(filepath):
    """Parse a .h file and return list of (registryID, offset, convid, dataSize, dataType, label)
    for uncommented LabelDef entries only."""
    entries = []
    # Match uncommented LabelDef entries like: {0x10,0,217,1,-1,"Operation Mode"},
    pattern = re.compile(
        r"^\s*\{"
        r"\s*(0x[0-9a-fA-F]+|\d+)\s*,"   # registryID
        r"\s*(\d+)\s*,"                    # offset
        r"\s*(\d+)\s*,"                    # convid
        r"\s*(\d+)\s*,"                    # dataSize
        r"\s*(-?\d+)\s*,"                  # dataType
        r'\s*"([^"]*)"'                    # label
        r"\s*\}"
    )
    with open(filepath, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            stripped = line.lstrip()
            # Skip commented lines
            if stripped.startswith("//"):
                continue
            m = pattern.search(line)
            if m:
                registry_id = int(m.group(1), 0)
                offset = int(m.group(2))
                convid = int(m.group(3))
                data_size = int(m.group(4))
                data_type = int(m.group(5))
                label = m.group(6)
                entries.append((registry_id, offset, convid, data_size, data_type, label))
    return entries


def generate_yaml(header_name, entries):
    """Generate YAML string for a list of parsed LabelDef entries."""
    sensors = []
    binary_sensors = []
    seen_uids = set()

    for _reg, _off, convid, _dsz, data_type, label in entries:
        if should_skip(label):
            continue

        uid = slugify(label)
        if uid in seen_uids:
            continue
        seen_uids.add(uid)

        if convid in BINARY_CONVIDS:
            dc = binary_device_class(label)
            entry = {
                "name": label,
                "unique_id": uid,
                "state": f"{{{{ state_attr('sensor.althermasensors','{label}') == 'ON' }}}}",
                "availability": "{{ states('sensor.althermasensors') not in ['unavailable','unknown'] }}",
            }
            if dc:
                entry["device_class"] = dc
            binary_sensors.append(entry)

        elif convid in TEXT_CONVIDS:
            entry = {
                "name": label,
                "unique_id": uid,
                "state": f"{{{{ state_attr('sensor.althermasensors','{label}') }}}}",
                "availability": "{{ states('sensor.althermasensors') not in ['unavailable','unknown'] }}",
            }
            sensors.append(entry)

        elif data_type == 1 or convid in PRESSURE_TO_TEMP_CONVIDS:
            # Check if label matches a special numeric pattern (e.g. delta T → K)
            numeric_override = classify_numeric(label)
            if numeric_override:
                unit, dc = numeric_override
                entry = {
                    "name": label,
                    "unique_id": uid,
                    "state": f"{{{{ state_attr('sensor.althermasensors','{label}') | float(0) }}}}",
                    "state_class": "measurement",
                    "availability": "{{ states('sensor.althermasensors') not in ['unavailable','unknown'] }}",
                }
                if unit:
                    entry["unit_of_measurement"] = unit
                if dc:
                    entry["device_class"] = dc
            else:
                # Temperature sensor
                entry = {
                    "name": label,
                    "unique_id": uid,
                    "state": f"{{{{ state_attr('sensor.althermasensors','{label}') | float(0) }}}}",
                    "unit_of_measurement": "\u00b0C",
                    "device_class": "temperature",
                    "state_class": "measurement",
                    "availability": "{{ states('sensor.althermasensors') not in ['unavailable','unknown'] }}",
                }
            sensors.append(entry)

        elif data_type == 2:
            # Pressure sensor
            if re.search(r"\bwater pressure\b", label, re.IGNORECASE):
                unit = "bar"
            else:
                unit = "kgcm2"
            entry = {
                "name": label,
                "unique_id": uid,
                "state": f"{{{{ state_attr('sensor.althermasensors','{label}') | float(0) }}}}",
                "unit_of_measurement": unit,
                "device_class": "pressure",
                "state_class": "measurement",
                "availability": "{{ states('sensor.althermasensors') not in ['unavailable','unknown'] }}",
            }
            sensors.append(entry)

        elif data_type == -1 and convid not in BINARY_CONVIDS and convid not in TEXT_CONVIDS:
            # Other numeric sensor
            classification = classify_numeric(label)
            if classification:
                unit, dc = classification
            else:
                unit = None
                dc = None
            entry = {
                "name": label,
                "unique_id": uid,
                "state": f"{{{{ state_attr('sensor.althermasensors','{label}') | float(0) }}}}",
                "state_class": "measurement",
                "availability": "{{ states('sensor.althermasensors') not in ['unavailable','unknown'] }}",
            }
            if unit:
                entry["unit_of_measurement"] = unit
            if dc:
                entry["device_class"] = dc
            sensors.append(entry)

    return format_yaml(header_name, sensors, binary_sensors)


def yaml_quote(value):
    """Quote a YAML string value if it contains special characters."""
    if isinstance(value, str) and (
        "{{" in value or "'" in value or ":" in value or "{" in value
    ):
        # Use double quotes, escaping internal double quotes
        return '"' + value.replace("\\", "\\\\").replace('"', '\\"') + '"'
    if isinstance(value, str):
        return f'"{value}"'
    return str(value)


def format_yaml(header_name, sensors, binary_sensors):
    """Format the final YAML output manually to get exact control over formatting."""
    lines = [
        f"# Auto-generated Home Assistant template sensors for:",
        f"# {header_name}",
        f"# Generated by contrib/generate_ha_sensors.py",
        "",
        "template:",
    ]

    if sensors:
        lines.append("  - sensor:")
        for i, s in enumerate(sensors):
            prefix = "      - "
            indent = "        "
            lines.append(f"{prefix}name: {yaml_quote(s['name'])}")
            lines.append(f"{indent}unique_id: {yaml_quote(s['unique_id'])}")
            lines.append(f"{indent}state: {yaml_quote(s['state'])}")
            if "unit_of_measurement" in s:
                lines.append(f"{indent}unit_of_measurement: {yaml_quote(s['unit_of_measurement'])}")
            if "device_class" in s:
                lines.append(f"{indent}device_class: {s['device_class']}")
            if "state_class" in s:
                lines.append(f"{indent}state_class: {s['state_class']}")
            lines.append(f"{indent}availability: {yaml_quote(s['availability'])}")

    if binary_sensors:
        # binary_sensor is a sibling of sensor under the same template list item
        if sensors:
            lines.append("    binary_sensor:")
        else:
            lines.append("  - binary_sensor:")
        for i, b in enumerate(binary_sensors):
            prefix = "      - "
            indent = "        "
            lines.append(f"{prefix}name: {yaml_quote(b['name'])}")
            lines.append(f"{indent}unique_id: {yaml_quote(b['unique_id'])}")
            lines.append(f"{indent}state: {yaml_quote(b['state'])}")
            if "device_class" in b:
                lines.append(f"{indent}device_class: {b['device_class']}")
            lines.append(f"{indent}availability: {yaml_quote(b['availability'])}")

    lines.append("")
    return "\n".join(lines)


def main():
    if not os.path.isdir(DEF_DIR):
        print(f"Error: Definition directory not found: {DEF_DIR}", file=sys.stderr)
        sys.exit(1)

    os.makedirs(OUTPUT_DIR, exist_ok=True)

    # Only process top-level .h files (English only, skip subdirectories)
    header_files = sorted(
        f for f in os.listdir(DEF_DIR)
        if f.endswith(".h") and os.path.isfile(os.path.join(DEF_DIR, f))
    )

    if not header_files:
        print("No header files found.", file=sys.stderr)
        sys.exit(1)

    generated = 0
    for hfile in header_files:
        filepath = os.path.join(DEF_DIR, hfile)
        entries = parse_header(filepath)
        if not entries:
            print(f"  Skipping {hfile} (no uncommented entries)")
            continue

        header_name = hfile.replace(".h", "")
        yaml_content = generate_yaml(header_name, entries)

        out_name = re.sub(r"[^\w\-.]", "_", header_name) + ".yaml"
        out_path = os.path.join(OUTPUT_DIR, out_name)

        with open(out_path, "w", encoding="utf-8") as f:
            f.write(yaml_content)

        print(f"  Generated {out_name} ({len(entries)} entries)")
        generated += 1

    print(f"\nDone. Generated {generated} YAML files in {OUTPUT_DIR}")


if __name__ == "__main__":
    main()
