
import ida_name
import ida_bytes
import ida_kernwin
import ida_idaapi
import os


def rename_offsets():

    # Open file selection dialog
    txt_file = ida_kernwin.ask_file(
        False,
        "*.txt",
        "Select offset_names.txt"
    )

    if not txt_file:
        print("[!] File selection cancelled.")
        return

    renamed = 0
    failed = 0

    print(f"\n[*] Loading: {txt_file}\n")

    with open(txt_file, "r", encoding="utf-8") as f:
        for line_num, line in enumerate(f, 1):

            line = line.strip()

            # Skip empty lines and comments
            if not line or line.startswith("#"):
                continue

            try:
                parts = line.split(maxsplit=1)

                if len(parts) != 2:
                    print(f"[!] Invalid line {line_num}: {line}")
                    failed += 1
                    continue

                ea = int(parts[0], 0)
                new_name = parts[1].strip()

                # Check whether address exists in IDA
                if not ida_bytes.is_loaded(ea):
                    print(f"[-] Offset not loaded: {hex(ea)}")
                    failed += 1
                    continue

                # Get original name
                original_name = ida_name.get_name(ea)

                if not original_name:
                    original_name = f"offset_{ea:X}"

                # Rename offset / data label
                if ida_name.set_name(
                    ea,
                    new_name,
                    ida_name.SN_FORCE
                ):
                    print(
                        f"[+] {hex(ea)}: "
                        f"{original_name} -> {new_name}"
                    )
                    renamed += 1
                else:
                    print(f"[-] Failed to rename: {new_name}")
                    failed += 1

            except Exception as e:
                print(f"[!] Error on line {line_num}: {e}")
                failed += 1

    print("\n========== SUMMARY ==========")
    print(f"Renamed: {renamed}")
    print(f"Failed:  {failed}")
    print(f"File: {os.path.basename(txt_file)}")


if __name__ == "__main__":
    rename_offsets()
