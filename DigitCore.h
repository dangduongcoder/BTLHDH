#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace digits {

constexpr int kImageSide = 28;
constexpr int kPixelCount = kImageSide * kImageSide;
constexpr int kLabelCount = 10;
constexpr char kDefaultDataset[] = "digits.csv";

using Pixels = std::array<std::uint8_t, kPixelCount>;

struct Sample {
    int label;
    Pixels pixels;
};

struct DatasetRevision {
    // An absent file and an existing empty file are different revisions.
    std::optional<std::string> contents;
};

enum class Metric { Euclidean, Manhattan };
enum class Voting { Uniform, Weighted };
enum class ImageMode { Grayscale, Binary };

struct Neighbor {
    std::size_t index;
    int label;
    double distance;
};

struct Prediction {
    int label;
    std::size_t supportingVotes;
    std::size_t totalVotes;
    double scoreShare;
    std::vector<Neighbor> neighbors;
};

std::optional<Pixels> Normalize(const std::uint8_t* ink, int width, int height);
bool ReadDataset(const std::string& path, std::vector<Sample>& samples,
    std::string& error);
bool ReadEditableDataset(const std::string& path, bool allowMissing,
    std::vector<Sample>& samples, DatasetRevision& revision, std::string& error);
bool SaveDataset(const std::string& path, const std::vector<Sample>& samples,
    DatasetRevision& revision, std::string& error);
std::optional<Prediction> Predict(const std::vector<Sample>& samples,
    const Pixels& query, std::size_t k, Metric metric, Voting voting, ImageMode mode);

} // namespace digits
