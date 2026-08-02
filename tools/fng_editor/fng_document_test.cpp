#include "fng_document.hpp"

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FNG editor test failed: " << message << '\n';
        std::exit(1);
    }
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "usage: CopPlayerFngDocumentTest <raw.fng>\n";
        return 2;
    }
    std::string error;
    cpa::tools::fng::CDocument document;
    Require(document.Load(argv[1], error), error.c_str());
    Require(document.Objects().size() > 200u, "object table is incomplete");
    Require(
        document.ResourceNames().size() > 40u,
        "RsNm resource table is incomplete");
    Require(
        document.ResourceNames().front() == "(Multi-Textured Image)",
        "first RsNm resource has an unexpected value");
    const auto original = document.Bytes();

    std::size_t textObject = document.Objects().size();
    for (std::size_t i = 0; i < document.Objects().size(); ++i)
    {
        if (document.Objects()[i].nNameHash == 0x19398802u)
        {
            textObject = i;
            break;
        }
    }
    Require(textObject < document.Objects().size(), "known text node not found");
    const std::wstring oldText = document.Objects()[textObject].wszText;
    Require(
        document.SetText(
            textObject,
            L"Police service statistic with a longer value",
            error),
        error.c_str());
    Require(document.Bytes().size() > original.size(), "text did not grow");
    Require(
        document.SetText(textObject, oldText, error),
        error.c_str());
    Require(document.Bytes() == original, "text round-trip changed unknown data");

    float originalX = 0.0f;
    Require(
        document.ReadPropertyFloat(
            3u, cpa::tools::fng::CDocument::Tag('S', 'A'), 7u, originalX),
        "known image X is missing");
    Require(
        document.SetPropertyFloat(
            3u, cpa::tools::fng::CDocument::Tag('S', 'A'), 7u,
            originalX + 1.0f, error),
        error.c_str());
    Require(
        document.SetPropertyFloat(
            3u, cpa::tools::fng::CDocument::Tag('S', 'A'), 7u,
            originalX, error),
        error.c_str());
    Require(document.Bytes() == original, "drag coordinate round-trip changed data");

    const std::size_t source = 74u;
    std::size_t clone = 0;
    Require(
        document.CloneObject(
            source, 0xC0DEC0DEu,
            document.Objects()[source].nParentId,
            clone, error),
        error.c_str());
    Require(clone + 1u == document.Objects().size(), "clone index is invalid");
    Require(
        document.Objects()[clone].nNameHash == 0xC0DEC0DEu,
        "clone hash was not rewritten");
    Require(document.DeleteObject(clone, error), error.c_str());
    Require(document.Bytes() == original, "clone/delete round-trip changed data");

    Require(document.Validate(error), error.c_str());
    std::cout << "FNG editor parser passed: "
              << document.Objects().size() << " objects\n";
    return 0;
}
