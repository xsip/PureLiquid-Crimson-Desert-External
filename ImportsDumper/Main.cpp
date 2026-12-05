#include <ImportsDumper/Include.h>

#include <algorithm>
#include <cctype>
#include <string>


namespace Globals {
    LiquidHookEx::Process* pProc = nullptr;
    LiquidHookEx::RemoteModule* pExeMod = nullptr;
}
using namespace Globals;


struct ImportEntry
{
    uintptr_t address = 0;
    std::string module;
    std::string function;
    WORD ordinal = 0;
    bool byOrdinal = false;
};

template <typename T>
bool ReadRemote(uintptr_t address, T& out)
{
    auto bytes = pProc->ReadBytes(address, sizeof(T));

    if (bytes.size() != sizeof(T))
        return false;

    std::memcpy(&out, bytes.data(), sizeof(T));
    return true;
}

std::string ReadRemoteString(uintptr_t address)
{
    return pProc->ReadString(address, 512);
}

template <typename ThunkType>
void ReadImportThunks(
    uintptr_t imageBase,
    uintptr_t thunkRva,
    uintptr_t firstThunkRva,
    uintptr_t moduleNameRva,
    std::vector<ImportEntry>& imports)
{
    const uintptr_t thunkAddress = imageBase + thunkRva;
    const uintptr_t iatAddress = imageBase + firstThunkRva;

    const std::string module = ReadRemoteString(
        imageBase + moduleNameRva);

    for (size_t i = 0; i < 65536; ++i)
    {
        ThunkType thunk{};

        if (!ReadRemote(
            thunkAddress + i * sizeof(ThunkType),
            thunk))
            break;

        if (thunk.u1.AddressOfData == 0)
            break;

        ImportEntry entry;
        entry.module = module;

        // This is the address of the IAT pointer slot.
        entry.address = iatAddress + i * sizeof(ThunkType);

        if (thunk.u1.Ordinal & IMAGE_ORDINAL_FLAG)
        {
            entry.byOrdinal = true;
            entry.ordinal = static_cast<WORD>(
                thunk.u1.Ordinal & 0xFFFF);
        }
        else
        {
            const uintptr_t importByName =
                imageBase + thunk.u1.AddressOfData;

            entry.function = ReadRemoteString(
                importByName + sizeof(WORD));
        }

        imports.push_back(std::move(entry));
    }
}

std::vector<ImportEntry> DumpImports(
    uintptr_t imageBase,
    bool is64Bit)
{
    std::vector<ImportEntry> imports;

    IMAGE_DOS_HEADER dos{};

    if (!ReadRemote(imageBase, dos))
        return imports;

    if (dos.e_magic != IMAGE_DOS_SIGNATURE)
        return imports;

    if (dos.e_lfanew <= 0)
        return imports;

    const uintptr_t ntAddress =
        imageBase + static_cast<uintptr_t>(dos.e_lfanew);

    DWORD signature{};

    if (!ReadRemote(ntAddress, signature))
        return imports;

    if (signature != IMAGE_NT_SIGNATURE)
        return imports;

    IMAGE_FILE_HEADER fileHeader{};

    if (!ReadRemote(
        ntAddress + sizeof(DWORD),
        fileHeader))
        return imports;

    const uintptr_t optionalAddress =
        ntAddress + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER);

    WORD magic{};

    if (!ReadRemote(optionalAddress, magic))
        return imports;

    IMAGE_DATA_DIRECTORY importDirectory{};

    if (is64Bit)
    {
        if (magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
            return imports;

        IMAGE_OPTIONAL_HEADER64 optional{};

        if (!ReadRemote(optionalAddress, optional))
            return imports;

        importDirectory =
            optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    }
    else
    {
        if (magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
            return imports;

        IMAGE_OPTIONAL_HEADER32 optional{};

        if (!ReadRemote(optionalAddress, optional))
            return imports;

        importDirectory =
            optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    }

    if (importDirectory.VirtualAddress == 0 ||
        importDirectory.Size < sizeof(IMAGE_IMPORT_DESCRIPTOR))
        return imports;

    const uintptr_t importAddress =
        imageBase + importDirectory.VirtualAddress;

    const size_t maxDescriptors =
        importDirectory.Size / sizeof(IMAGE_IMPORT_DESCRIPTOR);

    for (size_t i = 0; i < maxDescriptors; ++i)
    {
        IMAGE_IMPORT_DESCRIPTOR descriptor{};

        if (!ReadRemote(
            importAddress + i * sizeof(descriptor),
            descriptor))
            break;

        if (descriptor.Name == 0)
            break;

        const DWORD thunkRva =
            descriptor.OriginalFirstThunk
            ? descriptor.OriginalFirstThunk
            : descriptor.FirstThunk;

        if (thunkRva == 0)
            continue;

        if (is64Bit)
        {
            ReadImportThunks<IMAGE_THUNK_DATA64>(
                imageBase,
                thunkRva,
                descriptor.FirstThunk,
                descriptor.Name,
                imports);

        }
        else
        {
            ReadImportThunks<IMAGE_THUNK_DATA32>(
                imageBase,
                thunkRva,
                descriptor.FirstThunk,
                descriptor.Name,
                imports);
        }
    }

    return imports;
}

void PrintResolvedImports(
    const std::vector<ImportEntry>& imports,
    uintptr_t imageBase)
{
    for (const auto& entry : imports)
    {
        if (entry.byOrdinal)
            continue;

        std::string module = entry.module;

        const size_t ext = module.find(".dll");

        if (ext != std::string::npos)
            module.replace(ext, 4, "_DLL");


        auto sanitize = [](std::string& str)
            {
                for (char& c : str)
                {
                    if (c == '-' || c == '?')
                        c = '_';
                }
            };

        sanitize(module);

        std::string function = entry.function;
        sanitize(function);

        for (char& c : module)
        {
            c = static_cast<char>(
                std::toupper(static_cast<unsigned char>(c)));
        }

        printf("    0x%llX: \"%s_%s\",\n",
            static_cast<unsigned long long>(
                entry.address - imageBase),
            module.c_str(),
            function.c_str());
    }
}

void PrintImports(uintptr_t moduleBase, bool is64Bit)
{
    const auto imports = DumpImports(moduleBase, is64Bit);
    PrintResolvedImports(imports, moduleBase);
    return;
    for (const auto& entry : imports)
    {
        if (entry.byOrdinal)
        {
            printf("%s!Ordinal_%u\n",
                entry.module.c_str(),
                entry.ordinal);
        }
        else
        {
            printf("%s!%s\n",
                entry.module.c_str(),
                entry.function.c_str());
        }
    }
}



int main() {
    SetConsoleTitle("PureLiquid Crimson Desert Imports Dumper ");
    Sleep(500);
    LiquidHookEx::INIT("CrimsonDesert.exe");
    pProc = LiquidHookEx::proc;

    pExeMod = pProc->GetRemoteModule("CrimsonDesert.exe");
    system("cls");
    printf("pExeMod: 0x%p\n", pExeMod->GetAddr());

    PrintImports(pExeMod->GetAddr(), true);
    system("pause");

    return 1;
}