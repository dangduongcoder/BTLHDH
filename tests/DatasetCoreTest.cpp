#include "DigitCore.h"

#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unistd.h>

namespace {

std::string FileContents(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    assert(input);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

} // namespace

int main()
{
    char temporary[] = "/tmp/digitknn-test-XXXXXX";
    const char* directoryName = mkdtemp(temporary);
    assert(directoryName != nullptr);
    const std::filesystem::path directory(directoryName);
    const auto path = directory / "legacy.csv";

    // Old Creator format, with a CRLF and no terminator on the last row.
    {
        std::ofstream legacy(path, std::ios::binary);
        legacy << '3';
        for (int i = 0; i < digits::kPixelCount; ++i)
            legacy << ',' << i % 256;
        legacy << "\r\n7";
        for (int i = 0; i < digits::kPixelCount; ++i)
            legacy << ",128";
    }

    std::vector<digits::Sample> edits;
    digits::DatasetRevision revision;
    std::string error;
    assert(digits::ReadEditableDataset(path.string(), false, edits, revision, error));
    assert(edits.size() == 2 && edits[0].label == 3 && edits[1].label == 7);
    const auto original = FileContents(path);
    const auto originalPixels = edits[0].pixels;
    edits[0].label = 8;
    edits[1].pixels.fill(255);
    edits.push_back({4, {}});
    assert(FileContents(path) == original);
    assert(digits::SaveDataset(path.string(), edits, revision, error));

    std::vector<digits::Sample> loaded;
    assert(digits::ReadDataset(path.string(), loaded, error));
    assert(loaded.size() == 3 && loaded[0].label == 8 && loaded[0].pixels == originalPixels);
    assert(loaded[1].label == 7 && loaded[1].pixels == edits[1].pixels && loaded[2].label == 4);

    const auto invalid = directory / "invalid.csv";
    std::ofstream(invalid) << "5,12\n";
    assert(!digits::ReadEditableDataset(invalid.string(), false, loaded, revision, error));
    assert(loaded.size() == 3 && error.find("line 1") != std::string::npos);

    std::ofstream(path, std::ios::app) << '\n';
    const auto external = FileContents(path);
    const auto previousRevision = revision.contents;
    assert(!digits::SaveDataset(path.string(), {}, revision, error));
    assert(error.find("changed on disk") != std::string::npos);
    assert(FileContents(path) == external && revision.contents == previousRevision);

    assert(digits::ReadEditableDataset(path.string(), false, loaded, revision, error));
    assert(digits::SaveDataset(path.string(), {}, revision, error));
    assert(FileContents(path).empty() && revision.contents == std::string());
    assert(digits::ReadDataset(path.string(), loaded, error) && loaded.empty());

    const auto fresh = directory / "new.csv";
    assert(digits::ReadEditableDataset(fresh.string(), true, loaded, revision, error));
    assert(!revision.contents && loaded.empty());
    std::ofstream(fresh).close();
    assert(!digits::SaveDataset(fresh.string(), edits, revision, error));
    assert(FileContents(fresh).empty());
    std::filesystem::remove(fresh);
    assert(digits::SaveDataset(fresh.string(), edits, revision, error));

    const auto disappearing = directory / "disappearing";
    std::filesystem::create_directory(disappearing);
    const auto unavailable = disappearing / "digits.csv";
    assert(digits::ReadEditableDataset(unavailable.string(), true, loaded, revision, error));
    std::filesystem::remove(disappearing);
    assert(!digits::SaveDataset(unavailable.string(), edits, revision, error));
    assert(!revision.contents && edits.size() == 3);

    std::filesystem::remove(path);
    std::filesystem::remove(invalid);
    std::filesystem::remove(fresh);
    assert(std::filesystem::remove(directory)); // Also checks that no temp file leaked.
    std::cout << "Dataset storage checks passed.\n";
}
