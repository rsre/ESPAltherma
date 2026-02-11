#!/usr/bin/env python3
"""Convert ESPAltherma .h definition files to JSON model files.

Parses both commented (//) and uncommented LabelDef entries from .h files
and produces JSON model definitions for the ESPHome component.

Usage:
    python scripts/convert_defs.py [--input include/def] [--output models]
"""

import argparse
import json
import os
import re
import sys


# Regex to match LabelDef entries (both commented and uncommented)
# Matches: //{0x10,0,217,1,-1,"Operation Mode"},
# and:      {0x10,0,217,1,-1,"Operation Mode"},
LABEL_RE = re.compile(
    r"^\s*(?://\s*)?"  # optional comment prefix
    r"\{(0x[0-9a-fA-F]+)\s*,"  # registry_id
    r"\s*(\d+)\s*,"  # offset
    r"\s*(\d+)\s*,"  # conv_id
    r"\s*(\d+)\s*,"  # data_size
    r"\s*(-?\d+)\s*,"  # data_type
    r'\s*"([^"]+)"\s*\}'  # label
)

# Regex to detect protocol override
PROTOCOL_RE = re.compile(r"#define\s+PROTOCOL\s+'([IS])'")

# Skip list for sensor IDs (same as ha_discovery.h shouldSkipLabel)
SKIP_LABELS = {
    "Not in use",
    "None",
    "Data Enable/Disable",
    "NextDataGrid",
    "In-Out separator",
}

# Conv IDs that produce binary sensors
BINARY_CONV_IDS = {200, 300, 301, 302, 303, 304, 305, 306, 307}

# Conv IDs that produce text sensors
TEXT_CONV_IDS = {201, 203, 204, 211, 215, 216, 217, 315, 316}


def slugify(label):
    """Convert a label to a slug ID."""
    result = []
    prev_underscore = False
    for ch in label:
        if ch.isalnum():
            result.append(ch.lower())
            prev_underscore = False
        else:
            if not prev_underscore and result:
                result.append("_")
                prev_underscore = True
    # trim trailing underscore
    s = "".join(result)
    return s.rstrip("_")


def classify_sensor(conv_id, data_type, label):
    """Classify a sensor entry into type, unit, and device_class."""
    if label.startswith("*"):
        return "skip", None, None
    if label in SKIP_LABELS:
        return "skip", None, None
    if label.startswith("Override CMD") or label.startswith("Override All Clear"):
        return "skip", None, None

    if conv_id in BINARY_CONV_IDS:
        return "binary_sensor", None, None

    if conv_id in TEXT_CONV_IDS:
        return "text_sensor", None, None

    # Numeric sensor - determine unit and device_class
    label_lower = label.lower()
    unit = None
    device_class = None

    if "delta t" in label_lower or "delta-t" in label_lower:
        unit = "K"
    elif "(a)" in label_lower or "current" in label_lower:
        unit = "A"
        device_class = "current"
    elif "voltage" in label_lower or "(v)" in label_lower:
        unit = "V"
        device_class = "voltage"
    elif "flow sensor" in label_lower and "l/min" in label_lower:
        unit = "l/min"
    elif "frequency" in label_lower and "rps" in label_lower:
        unit = "rps"
        device_class = "frequency"
    elif "fan" in label_lower and "(step)" in label_lower:
        unit = "step"
    elif "expansion valve" in label_lower and "(pls)" in label_lower:
        unit = "pls"
    elif "water pump signal" in label_lower:
        unit = "%"
    elif "cop" in label_lower:
        unit = "COP"
    elif data_type == 1 or (401 <= conv_id <= 406):
        unit = "\u00b0C"
        device_class = "temperature"
    elif data_type == 2:
        if "water pressure" in label_lower:
            unit = "bar"
        else:
            unit = "kgcm2"
        device_class = "pressure"

    return "sensor", unit, device_class


def parse_h_file(filepath):
    """Parse a .h definition file and return (name, protocol, sensors)."""
    sensors = []
    protocol = "I"
    seen_ids = set()

    basename = os.path.splitext(os.path.basename(filepath))[0]

    with open(filepath, "r", encoding="utf-8", errors="replace") as f:
        content = f.read()

    # Detect protocol override
    m = PROTOCOL_RE.search(content)
    if m:
        protocol = m.group(1)

    for line in content.splitlines():
        m = LABEL_RE.match(line)
        if not m:
            continue

        registry_id = m.group(1)
        offset = int(m.group(2))
        conv_id = int(m.group(3))
        data_size = int(m.group(4))
        data_type = int(m.group(5))
        label = m.group(6)

        sensor_type, unit, device_class = classify_sensor(conv_id, data_type, label)
        if sensor_type == "skip":
            continue

        sensor_id = slugify(label)

        # Handle duplicate IDs by appending a suffix
        original_id = sensor_id
        counter = 2
        while sensor_id in seen_ids:
            sensor_id = f"{original_id}_{counter}"
            counter += 1
        seen_ids.add(sensor_id)

        entry = {
            "id": sensor_id,
            "registry_id": registry_id,
            "offset": offset,
            "conv_id": conv_id,
            "data_size": data_size,
            "data_type": data_type,
            "label": label,
            "type": sensor_type,
        }
        if unit:
            entry["unit"] = unit
        if device_class:
            entry["device_class"] = device_class

        sensors.append(entry)

    # Build human-readable name from filename
    name = basename.replace("(", " ").replace(")", " ").strip()

    return name, protocol, sensors


def filename_to_model_name(filepath):
    """Convert a .h filename to a JSON model filename."""
    basename = os.path.splitext(os.path.basename(filepath))[0]
    # Replace problematic characters
    name = basename
    name = re.sub(r"[^a-zA-Z0-9_\-]", "_", name)
    # Collapse multiple underscores
    name = re.sub(r"_+", "_", name)
    name = name.strip("_")
    return name


def convert_file(input_path, output_dir, locale=""):
    """Convert a single .h file to JSON."""
    name, protocol, sensors = parse_h_file(input_path)

    if not sensors:
        print(f"  WARNING: No sensors found in {input_path}", file=sys.stderr)
        return None

    model_name = filename_to_model_name(input_path)
    model = {
        "name": name,
        "protocol": protocol,
        "sensors": sensors,
    }

    if locale:
        out_dir = os.path.join(output_dir, locale)
    else:
        out_dir = output_dir

    os.makedirs(out_dir, exist_ok=True)
    output_path = os.path.join(out_dir, f"{model_name}.json")

    with open(output_path, "w", encoding="utf-8") as f:
        json.dump(model, f, indent=2, ensure_ascii=False)

    print(f"  {os.path.relpath(input_path)} -> {os.path.relpath(output_path)} ({len(sensors)} sensors)")
    return model_name


def main():
    parser = argparse.ArgumentParser(description="Convert ESPAltherma .h definitions to JSON models")
    parser.add_argument("--input", default="include/def", help="Input directory with .h files")
    parser.add_argument("--output", default="models", help="Output directory for JSON files")
    args = parser.parse_args()

    input_dir = args.input
    output_dir = args.output

    if not os.path.isdir(input_dir):
        print(f"Error: Input directory not found: {input_dir}", file=sys.stderr)
        sys.exit(1)

    os.makedirs(output_dir, exist_ok=True)

    # Locale directory mapping
    locale_map = {
        "French": "fr",
        "German": "de",
        "Italian": "it",
        "Spanish": "es",
        "Japanese": "ja",
    }

    total = 0

    # Convert root-level .h files
    print("Converting root definition files:")
    for fname in sorted(os.listdir(input_dir)):
        fpath = os.path.join(input_dir, fname)
        if os.path.isfile(fpath) and fname.endswith(".h") and fname != "labeldef.h":
            result = convert_file(fpath, output_dir)
            if result:
                total += 1

    # Convert locale subdirectories
    for dirname, locale_code in locale_map.items():
        locale_dir = os.path.join(input_dir, dirname)
        if not os.path.isdir(locale_dir):
            continue
        print(f"\nConverting {dirname} ({locale_code}) definition files:")
        for fname in sorted(os.listdir(locale_dir)):
            fpath = os.path.join(locale_dir, fname)
            if os.path.isfile(fpath) and fname.endswith(".h") and fname != "labeldef.h":
                result = convert_file(fpath, output_dir, locale=locale_code)
                if result:
                    total += 1

    print(f"\nDone. Converted {total} model files to {output_dir}/")


if __name__ == "__main__":
    main()
