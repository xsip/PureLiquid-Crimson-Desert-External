#include <Windows.h>
#include <cstdint>
#include <GlobalData/Include.h>
#include <LiquidHookEx/Include.h>

namespace Globals {
    LiquidHookEx::Process* pProc = nullptr;
    LiquidHookEx::RemoteModule* pExeMod = nullptr;
}

#include <cstring>
#include <string>
#include <vector>
#include <unordered_set>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <limits>

using namespace Globals;

uintptr_t GetModuleBase()
{
    return pExeMod->GetAddr();
}

size_t GetModuleSize()
{
    return static_cast<size_t>(pExeMod->GetSize());
}

template<typename T>
bool ReadValue(
    const std::vector<uint8_t>& image,
    size_t offset,
    T& value
)
{
    if (offset > image.size() ||
        sizeof(T) > image.size() - offset)
    {
        return false;
    }

    std::memcpy(&value, image.data() + offset, sizeof(T));
    return true;
}

bool IsRangeValid(
    size_t offset,
    size_t size,
    size_t imageSize
)
{
    return offset <= imageSize &&
        size <= imageSize - offset;
}

std::string Hex(uintptr_t value)
{
    std::ostringstream stream;

    stream << "0x"
        << std::uppercase
        << std::hex
        << value;

    return stream.str();
}

struct TypeDescriptor64
{
    uint64_t pVFTable;
    uint64_t spare;
    char name[1];
};

struct CompleteObjectLocator64
{
    uint32_t signature;
    uint32_t offset;
    uint32_t cdOffset;
    uint32_t pTypeDescriptor;
    uint32_t pClassDescriptor;
    uint32_t pSelf;
};

struct ClassHierarchyDescriptor64
{
    uint32_t signature;
    uint32_t attributes;
    uint32_t numBaseClasses;
    uint32_t pBaseClassArray;
};

struct BaseClassDescriptor64
{
    uint32_t pTypeDescriptor;
    uint32_t numContainedBases;
    int32_t memberDisplacement;
    int32_t vbtableDisplacement;
    int32_t displacementInsideVBTable;
    uint32_t attributes;
    uint32_t pClassHierarchyDescriptor;
};

std::string DecodeMSVCName(const std::string& decorated)
{
    if (decorated.size() < 5 ||
        decorated.compare(0, 4, ".?AV") != 0 ||
        decorated.compare(
            decorated.size() - 2, 2, "@@"
        ) != 0)
    {
        return decorated;
    }

    std::string encoded =
        decorated.substr(4, decorated.size() - 6);

    std::vector<std::string> parts;

    std::stringstream stream(encoded);
    std::string part;

    while (std::getline(stream, part, '@'))
    {
        if (!part.empty())
            parts.push_back(part);
    }

    std::reverse(parts.begin(), parts.end());

    std::string result;

    for (const auto& p : parts)
    {
        if (!result.empty())
            result += "::";

        result += p;
    }

    return result;
}

struct RTTIResult
{
    std::string name;
    std::vector<std::string> bases;

    uintptr_t typeDescriptor;
    uintptr_t completeObjectLocator;
    uintptr_t vtable;

    uintptr_t vtableOffset;
};

std::string ReadRTTIName(
    const std::vector<uint8_t>& image,
    size_t offset
)
{
    if (offset >= image.size())
        return {};

    const char* text =
        reinterpret_cast<const char*>(image.data() + offset);

    size_t remaining = image.size() - offset;
    size_t length = 0;

    while (length < remaining && text[length] != '\0')
        ++length;

    if (length == remaining)
        return {};

    return std::string(text, length);
}

bool ResolveRVA(
    uint32_t rva,
    size_t size,
    size_t imageSize,
    size_t& result
)
{
    result = static_cast<size_t>(rva);

    return IsRangeValid(result, size, imageSize);
}

std::vector<std::string> ReadBaseClasses(
    const std::vector<uint8_t>& image,
    size_t chdOffset
)
{
    std::vector<std::string> bases;

    ClassHierarchyDescriptor64 chd{};

    if (!ReadValue(image, chdOffset, chd))
        return bases;

    if (chd.numBaseClasses == 0 ||
        chd.numBaseClasses > 1024)
    {
        return bases;
    }

    size_t baseArrayOffset;

    if (!ResolveRVA(
        chd.pBaseClassArray,
        chd.numBaseClasses * sizeof(uint32_t),
        image.size(),
        baseArrayOffset))
    {
        return bases;
    }

    for (uint32_t i = 0; i < chd.numBaseClasses; ++i)
    {
        uint32_t bcdRVA = 0;

        if (!ReadValue(
            image,
            baseArrayOffset + i * sizeof(uint32_t),
            bcdRVA))
        {
            continue;
        }

        size_t bcdOffset;

        if (!ResolveRVA(
            bcdRVA,
            sizeof(BaseClassDescriptor64),
            image.size(),
            bcdOffset))
        {
            continue;
        }

        BaseClassDescriptor64 bcd{};

        if (!ReadValue(image, bcdOffset, bcd))
            continue;

        size_t tdOffset;

        if (!ResolveRVA(
            bcd.pTypeDescriptor,
            sizeof(TypeDescriptor64),
            image.size(),
            tdOffset))
        {
            continue;
        }

        std::string decorated =
            ReadRTTIName(image, tdOffset + 0x10);

        if (decorated.empty())
            continue;

        bases.push_back(DecodeMSVCName(decorated));
    }

    return bases;
}


std::vector<RTTIResult> ScanRTTI(
    const std::vector<uint8_t>& image,
    uintptr_t moduleBase
)
{
    std::vector<RTTIResult> results;

    const size_t imageSize = image.size();

    struct TypeDescriptorInfo
    {
        size_t offset;
        std::string decoratedName;
    };

    std::vector<TypeDescriptorInfo> descriptors;

    for (size_t i = 0; i + 4 < imageSize; ++i)
    {
        if (std::memcmp(
            image.data() + i,
            ".?AV",
            4) != 0)
        {
            continue;
        }

        if (i < 0x10)
            continue;

        std::string decorated =
            ReadRTTIName(image, i);

        if (decorated.empty())
            continue;

        if (decorated.size() < 7 ||
            decorated.compare(
                decorated.size() - 2, 2, "@@") != 0)
        {
            continue;
        }

        size_t end = i + decorated.size();

        if (end >= imageSize || image[end] != '\0')
            continue;

        descriptors.push_back({
            i - 0x10,
            decorated
            });

        i = end;
    }

    for (const auto& td : descriptors)
    {
        const uint32_t tdRVA =
            static_cast<uint32_t>(td.offset);

        for (size_t colOffset = 0;
            colOffset + sizeof(CompleteObjectLocator64)
            <= imageSize;
            colOffset += 4)
        {
            CompleteObjectLocator64 col{};

            if (!ReadValue(image, colOffset, col))
                continue;

            if (col.signature != 1)
                continue;

            if (col.pTypeDescriptor != tdRVA)
                continue;

            if (col.pSelf != colOffset)
                continue;

            size_t chdOffset;

            if (!ResolveRVA(
                col.pClassDescriptor,
                sizeof(ClassHierarchyDescriptor64),
                imageSize,
                chdOffset))
            {
                continue;
            }

            uintptr_t colAddress =
                moduleBase + colOffset;

            for (size_t refOffset = 0;
                refOffset + sizeof(uintptr_t) <= imageSize;
                refOffset += sizeof(uintptr_t))
            {
                uintptr_t storedPointer = 0;

                if (!ReadValue(
                    image,
                    refOffset,
                    storedPointer))
                {
                    continue;
                }

                if (storedPointer != colAddress)
                    continue;

                size_t vtableOffset =
                    refOffset + sizeof(uintptr_t);

                if (vtableOffset + sizeof(uintptr_t) > imageSize)
                    continue;

                uintptr_t vtableAddress =
                    moduleBase + vtableOffset;

                RTTIResult result{};

                result.name =
                    DecodeMSVCName(td.decoratedName);

                result.bases =
                    ReadBaseClasses(image, chdOffset);

                result.typeDescriptor =
                    moduleBase + td.offset;

                result.completeObjectLocator =
                    colAddress;

                result.vtable =
                    vtableAddress;

                result.vtableOffset =
                    vtableOffset;

                results.push_back(std::move(result));
            }
        }
    }

    return results;
}

void DumpRTTI()
{
    const uintptr_t moduleBase = GetModuleBase();
    const size_t moduleSize = GetModuleSize();

    if (!moduleBase || !moduleSize)
        return;

    std::vector<uint8_t> image = pProc->ReadArray<uint8_t>(moduleBase, moduleSize);




    auto results = ScanRTTI(image, moduleBase);

    std::ofstream file(
        "crimson_desert_rtti_dump.txt",
        std::ios::out | std::ios::trunc
    );

    if (!file.is_open())
        return;

    std::unordered_set<std::string> seen;

    for (const auto& result : results)
    {

        std::string key =
            result.name + "|" + Hex(result.vtableOffset);

        if (!seen.insert(key).second)
            continue;

        file << result.name;

        for (const auto& base : result.bases)
            file << " : " << base;

        file << " : " << Hex(result.vtableOffset);

        file << '\n';
    }

    file.close();
}

int main() {
    SetConsoleTitle("PureLiquid Crimson Desert RTTI Dumper");
    LiquidHookEx::INIT("CrimsonDesert.exe");
    pProc = LiquidHookEx::proc;

    pExeMod = pProc->GetRemoteModule("CrimsonDesert.exe");
    printf("Starting!\n");
    DumpRTTI();
    printf("Done!\n");
    return 1;
}