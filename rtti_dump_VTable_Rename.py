import ida_name
import ida_bytes
import ida_kernwin
import os
import re

def sanitize_name(name):
    # Replace C++ namespace separators
    name = name.replace("::", "_")

    # Replace invalid characters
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
        print("Skipping line without valid address:", line)
        return

    ea = int(match.group(1), 16)

    # Everything before the address is the inheritance chain
    inheritance = line[:match.start()].strip()

    # Split the inheritance chain by " : "
    parts = inheritance.split(" : ")

    if not parts:
        return

    # First class name becomes the IDA name
    class_name = parts[0].strip()
    new_name = sanitize_name(class_name)

    # Rename the address
    if ida_name.set_name(ea, new_name, ida_name.SN_FORCE):
        print("Renamed:", hex(ea), "->", new_name)
    else:
        print("Failed to rename:", hex(ea))

    # Add inheritance chain as a non-repeatable comment
    if ida_bytes.set_cmt(ea, inheritance, 0):
        print("Comment added:", hex(ea))

def main():
    # Open file-selection dialog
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