import ida_name
import ida_bytes
import ida_kernwin
import re
import os


def sanitize_name(name):
    # Replace C++ namespace separators with a single underscore
    name = name.replace("::", "_")

    # Replace other invalid characters
    name = re.sub(r"[^a-zA-Z0-9_]", "_", name)

    # IDA names cannot start with a digit
    if name and name[0].isdigit():
        name = "_" + name

    return name


def process_line(line):
    line = line.strip()

    if not line:
        return

    # Extract the address at the end of the line
    match = re.search(r"(0x[0-9a-fA-F]+)\s*$", line)

    if not match:
        print("Skipping invalid line:", line)
        return

    ea = int(match.group(1), 16)

    # Everything before the address is the inheritance chain
    inheritance = line[:match.start()].strip()

    # Remove the trailing separator before splitting
    inheritance = inheritance.removesuffix(" :").strip()

    # Split using the exact separator, preserving "::"
    parts = [p.strip() for p in inheritance.split(" : ")]

    if not parts:
        return

    # First class name becomes the IDA name
    class_name = parts[0]
    new_name = sanitize_name(class_name)

    # Rename the address
    if ida_name.set_name(ea, new_name, ida_name.SN_FORCE):
        print("Renamed:", hex(ea), "->", new_name)
    else:
        print("Failed to rename:", hex(ea))

    # Remove duplicate self-naming entries
    base_classes = []

    for base in parts[1:]:
        if base and base != class_name:
            base_classes.append(base)

    # Convert each base class name separately
    base_classes = [sanitize_name(b) for b in base_classes]

    # Build the comment without a trailing colon
    if base_classes:
        comment = "BaseClasses: " + " : ".join(base_classes)
    else:
        comment = "BaseClasses: None"

    # Add a non-repeatable comment
    if ida_bytes.set_cmt(ea, comment, 0):
        print("Comment added:", hex(ea), "->", comment)


def main():
    file_path = ida_kernwin.ask_file(
        False,
        "*.txt",
        "Select class list text file"
    )

    if not file_path:
        print("No file selected.")
        return

    try:
        with open(file_path, "r", encoding="utf-8-sig") as f:
            lines = f.readlines()
    except Exception as e:
        print("Failed to read file:", e)
        return

    for line in lines:
        process_line(line)

    print("Finished processing:", os.path.basename(file_path))


main()