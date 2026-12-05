
#define NOMINMAX

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
#include <MSD/Include.h>

namespace Globals {
    LiquidHookEx::Process* pProc = nullptr;
    LiquidHookEx::RemoteModule* pExeMod = nullptr;
}
using namespace Globals;

const char* szfilePath = R"(C:\Program Files (x86)\Steam\steamapps\common\Crimson Desert\bin64\CrimsonDesert.exe)";

bool readAt(
    const std::vector<uint8_t>& data,
    uint64_t offset,
    void* output,
    size_t size)
{
    if (offset > data.size() ||
        size > data.size() - offset ||
        output == nullptr)
    {
        return false;
    }

    std::memcpy(
        output,
        data.data() + static_cast<size_t>(offset),
        size);

    return true;
}


bool ExportBinary(
    const std::vector<uint8_t>& data,
    const char* szfilePath)
{
    std::ofstream file(
        szfilePath,
        std::ios::binary | std::ios::out);

    if (!file)
    {
        std::cerr << "Failed to create file.\n";
        return false;
    }

    if (!data.empty())
    {
        file.write(
            reinterpret_cast<const char*>(data.data()),
            static_cast<std::streamsize>(data.size()));
    }

    if (!file)
    {
        std::cerr << "Failed to write file.\n";
        return false;
    }

    file.close();

    return true;
}

enum SectionToDump {
    RELOC,
    IMPDATA
};

SectionToDump sectionToDump = SectionToDump::RELOC;

int main()
{

    std::string sectionNameToFind = sectionToDump == SectionToDump::RELOC ? ".reloc" : ".impdata";
    std::string outFileName = sectionNameToFind + ".bin";

    SetConsoleTitle("PureLiquid Crimson Desert Missing Segment Dumper");

    std::ifstream input(szfilePath, std::ios::binary);

    if (!input)
    {
        std::cerr << "Failed to open file: "
            << szfilePath << "\n";
        return 1;
    }

    std::istreambuf_iterator<char> begin(input);
    std::istreambuf_iterator<char> end;

    std::vector<uint8_t> data(begin, end);

    input.close();

    if (data.empty())
    {
        std::cerr << "File is empty.\n";
        return 1;
    }

    IMAGE_DOS_HEADER dos{};

    if (!readAt(data, 0, &dos, sizeof(dos)) ||
        dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < 0)
    {
        std::cerr << "Invalid DOS header.\n";
        return 1;
    }

    const uint64_t peOffset =
        static_cast<uint64_t>(dos.e_lfanew);

    uint32_t signature = 0;

    if (!readAt(
        data,
        peOffset,
        &signature,
        sizeof(signature)) ||
        signature != IMAGE_NT_SIGNATURE)
    {
        std::cerr << "Invalid PE signature.\n";
        return 1;
    }

    IMAGE_FILE_HEADER fileHeader{};

    const uint64_t coffOffset =
        peOffset + sizeof(uint32_t);

    if (!readAt(
        data,
        coffOffset,
        &fileHeader,
        sizeof(fileHeader)))
    {
        std::cerr << "Invalid COFF header.\n";
        return 1;
    }


    const uint64_t optionalOffset =
        coffOffset + sizeof(IMAGE_FILE_HEADER);

    uint16_t magic = 0;

    if (!readAt(
        data,
        optionalOffset,
        &magic,
        sizeof(magic)))
    {
        std::cerr << "Missing optional header.\n";
        return 1;
    }

    uint64_t imageBase = 0;

    if (magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        IMAGE_OPTIONAL_HEADER32 opt{};

        if (fileHeader.SizeOfOptionalHeader <
            sizeof(IMAGE_OPTIONAL_HEADER32) ||
            !readAt(
                data,
                optionalOffset,
                &opt,
                sizeof(opt)))
        {
            std::cerr << "Invalid PE32 optional header.\n";
            return 1;
        }

        imageBase = opt.ImageBase;
    }
    else if (magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        IMAGE_OPTIONAL_HEADER64 opt{};

        if (fileHeader.SizeOfOptionalHeader <
            sizeof(IMAGE_OPTIONAL_HEADER64) ||
            !readAt(
                data,
                optionalOffset,
                &opt,
                sizeof(opt)))
        {
            std::cerr << "Invalid PE32+ optional header.\n";
            return 1;
        }

        imageBase = opt.ImageBase;
    }
    else
    {
        std::cerr << "Unsupported PE format.\n";
        return 1;
    }

    const uint64_t sectionTableOffset =
        optionalOffset + fileHeader.SizeOfOptionalHeader;

    const uint64_t sectionTableSize =
        static_cast<uint64_t>(fileHeader.NumberOfSections) *
        sizeof(IMAGE_SECTION_HEADER);

    if (sectionTableOffset > data.size() ||
        sectionTableSize > data.size() - sectionTableOffset)
    {
        std::cerr << "Invalid section table.\n";
        return 1;
    }

    for (uint16_t i = 0;
        i < fileHeader.NumberOfSections;
        ++i)
    {
        IMAGE_SECTION_HEADER section{};

        const uint64_t sectionOffset =
            sectionTableOffset +
            static_cast<uint64_t>(i) *
            sizeof(IMAGE_SECTION_HEADER);

        if (!readAt(
            data,
            sectionOffset,
            &section,
            sizeof(section)))
        {
            std::cerr << "Failed to read section header.\n";
            return 1;
        }

        const std::string name(
            reinterpret_cast<const char*>(section.Name),
            strnlen(
                reinterpret_cast<const char*>(section.Name),
                IMAGE_SIZEOF_SHORT_NAME));

        if (name != sectionNameToFind)
            continue;

        const uint64_t startRVA =
            section.VirtualAddress;

        const uint64_t virtualSize =
            section.Misc.VirtualSize;

        const uint64_t rawSize =
            section.SizeOfRawData;

        const uint64_t sectionSize =
            virtualSize != 0 ? virtualSize : rawSize;

        const uint64_t startVA =
            imageBase + startRVA;

        const uint64_t endRVA =
            startRVA + sectionSize;

        const uint64_t endVA =
            imageBase + endRVA;

        LiquidHookEx::INIT("CrimsonDesert.exe");
        pProc = LiquidHookEx::proc;

        pExeMod = pProc->GetRemoteModule("CrimsonDesert.exe");

        system("cls");
        auto missingSection = pProc->ReadBytes(startVA,endVA-startVA);
        if (ExportBinary(missingSection, outFileName.c_str())) {
            printf("1. Go to IDA -> Edit -> Segments -> Create Segments\n");
            printf("\tSegment Name: \".missing\"\n");
            printf("\tStart Adress: 0x%p\n", startVA);
            printf("\tEnd Adress: 0x%p\n", endVA);
            printf("\tBase: 0\n");
            printf("\tClass: \"DATA\"\n\n");
            printf("\t64 Bit Segment: \"CHECKED\"\n\n");
            printf("2. Go to File -> Load File -> Additional Binary file. ( %s ) \n", outFileName.c_str());
            printf("\tOpen \"missing_section.bin\"\n");
            printf("\tLoading segment (in paragraphs): 0x%p\n", startVA / 16);
            printf("\tLoading Offset: 0\n");
            printf("\tFile offset in bytes: 0\n");
            printf("\tCreate Segment: FALSE\n");
            printf("\tCode Segment: FALSE\n");
            printf("\tNumber of bytes: 0x%x\n\n", sectionSize);
            printf("3. Enjoy :)\n");
        }
        else {
            printf("Error dumping memory!!\n");
        }
        system("pause");
        return 0;
    }

    std::cerr << "Section .reloc not found.\n";

    return 1;
}
