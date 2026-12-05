import ida_bytes
import ida_name
import ida_segment
import ida_nalt
import idautils
import idc

# ============================================================
# Configuration
# ============================================================

DRY_RUN = False

SEGMENT_NAME = ".impdata"

# ============================================================
# Helpers
# ============================================================

def get_segment(name):
    """Find a segment by name."""
    for seg_ea in idautils.Segments():
        seg = ida_segment.getseg(seg_ea)

        if seg and ida_segment.get_segm_name(seg) == name:
            return seg

    return None


def read_ptr(ea):
    """Read an 8-byte pointer."""
    return ida_bytes.get_qword(ea)


def read_string(ea, max_len=512):
    """Read a null-terminated ASCII string."""
    if not ida_bytes.is_loaded(ea):
        return None

    data = ida_bytes.get_bytes(ea, max_len)

    if not data:
        return None

    end = data.find(b"\x00")

    if end == -1:
        return None

    try:
        return data[:end].decode("ascii")
    except UnicodeDecodeError:
        return None


def resolve_address(value):
    """
    Resolve a pointer or RVA to an address in IDA.

    Supports:
      - Absolute virtual addresses
      - RVAs relative to the image base
    """
    if ida_bytes.is_loaded(value):
        return value

    imagebase = ida_nalt.get_imagebase()

    ea = imagebase + value

    if ida_bytes.is_loaded(ea):
        return ea

    return value


def get_import_name(ea):
    """
    Read IMAGE_IMPORT_BY_NAME:
        WORD Hint;
        CHAR Name[];
    """
    name_ea = resolve_address(ea)

    return read_string(name_ea + 2)


def get_dll_name(descriptor_ea):
    """Read the DLL name from an import descriptor."""
    # IMAGE_IMPORT_DESCRIPTOR.Name is at +0x0C
    name_value = ida_bytes.get_dword(descriptor_ea + 0x0C)

    if not name_value:
        return None

    name_ea = resolve_address(name_value)

    dll = read_string(name_ea)

    if dll:
        return dll

    return None


def normalize_dll_name(dll):
    """Convert advapi32.dll to advapi32."""
    if dll.lower().endswith(".dll"):
        dll = dll[:-4]

    return dll


def make_valid_name(name):
    """Create a valid IDA identifier."""
    result = ""

    for ch in name:
        if ch.isalnum() or ch == "_":
            result += ch
        else:
            result += "_"

    if result and result[0].isdigit():
        result = "_" + result

    return result


# ============================================================
# Find import descriptors and associate them with IAT blocks
# ============================================================

def find_import_descriptors(iat_start, iat_end):
    """
    Find import descriptors by looking for cross-references
    to their FirstThunk fields.

    IMAGE_IMPORT_DESCRIPTOR.FirstThunk is at +0x10.
    """
    descriptors = {}

    for slot in range(iat_start, iat_end, 8):

        for xref in idautils.XrefsTo(slot, 0):

            # FirstThunk is a DWORD at descriptor + 0x10.
            descriptor_ea = xref.frm - 0x10

            if not ida_bytes.is_loaded(descriptor_ea + 0x10):
                continue

            dll = get_dll_name(descriptor_ea)

            if not dll:
                continue

            descriptors[slot] = normalize_dll_name(dll)

            print(
                f"[DESCRIPTOR] "
                f"IAT={slot:X} "
                f"DLL={dll}"
            )

    return descriptors


# ============================================================
# Main
# ============================================================

def rename_imports():

    seg = get_segment(SEGMENT_NAME)

    if not seg:
        print(f"[-] Segment {SEGMENT_NAME} not found")
        return

    iat_start = seg.start_ea
    iat_end = seg.end_ea

    print("=" * 60)
    print("Automatic import renamer")
    print(f"Segment: {SEGMENT_NAME}")
    print(f"Start:   {iat_start:X}")
    print(f"End:     {iat_end:X}")
    print(f"Dry run: {DRY_RUN}")
    print("=" * 60)

    # Find DLL names from import descriptors.
    descriptors = find_import_descriptors(
        iat_start,
        iat_end
    )

    # Sort descriptor starts so we can associate each IAT
    # entry with the closest preceding descriptor.
    descriptor_starts = sorted(descriptors.keys())

    if not descriptor_starts:
        print("[-] No import descriptors found")
        return

    count = 0
    renamed = 0

    # Walk the entire .impdata section.
    for slot in range(iat_start, iat_end, 8):

        ptr = read_ptr(slot)

        if not ptr:
            print(f"[{slot:X}] Null entry")
            continue

        name_ea = resolve_address(ptr)

        if not ida_bytes.is_loaded(name_ea):
            print(f"[{slot:X}] Invalid pointer: {ptr:X}")
            continue

        api_name = get_import_name(ptr)

        if not api_name:
            print(f"[{slot:X}] Invalid import-name record")
            continue

        # Find the DLL descriptor whose IAT starts at or
        # before this slot.
        dll = None

        for start in reversed(descriptor_starts):
            if start <= slot:
                dll = descriptors[start]
                break

        if not dll:
            print(f"[{slot:X}] No DLL association")
            continue

        new_name = make_valid_name(
            f"{dll}_{api_name}"
        )

        old_name = idc.get_name(slot)

        print(
            f"[{slot:X}] "
            f"{old_name or '<unnamed>'} "
            f"-> {new_name}"
        )

        if not DRY_RUN:
            result = ida_name.set_name(
                slot,
                new_name,
                ida_name.SN_FORCE
            )

            if result:
                renamed += 1
            else:
                print("    Rename failed")

        count += 1

    print("=" * 60)
    print(f"Processed: {count}")
    print(f"Renamed:   {renamed}")
    print("=" * 60)


rename_imports()