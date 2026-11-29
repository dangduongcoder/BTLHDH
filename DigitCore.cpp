#include "DigitCore.h"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace digits {
namespace {

constexpr int kInkBoxSide = 20;

// Average the coverage of a destination cell over its source rectangle.
std::uint8_t AverageInk(const std::uint8_t* ink, int stride,
    double left, double top, double right, double bottom)
{
    double total = 0;
    for (int y = static_cast<int>(top); y < static_cast<int>(std::ceil(bottom)); ++y) {
        const double overlapY = std::min(bottom, y + 1.0) - std::max(top, double(y));
        for (int x = static_cast<int>(left); x < static_cast<int>(std::ceil(right)); ++x) {
            const double overlapX = std::min(right, x + 1.0) - std::max(left, double(x));
            total += ink[y * stride + x] * overlapX * overlapY;
        }
    }
    return static_cast<std::uint8_t>(std::lround(total / ((right - left) * (bottom - top))));
}

bool ParseRow(std::string_view row, Sample& sample)
{
    for (int column = 0; column <= kPixelCount; ++column) {
        const auto comma = row.find(',');
        if ((column == kPixelCount) != (comma == std::string_view::npos))
            return false;

        const auto field = row.substr(0, comma);
        int value = 0;
        const auto parsed = std::from_chars(field.data(), field.data() + field.size(), value);
        const int maximum = column == 0 ? kLabelCount - 1 : 255;
        if (parsed.ec != std::errc{} || parsed.ptr != field.data() + field.size()
            || value < 0 || value > maximum) {
            return false;
        }

        if (column == 0)
            sample.label = value;
        else
            sample.pixels[column - 1] = static_cast<std::uint8_t>(value);
        if (comma != std::string_view::npos)
            row.remove_prefix(comma + 1);
    }
    return true;
}

double Distance(const Pixels& a, const Pixels& b, Metric metric, ImageMode mode)
{
    int sum = 0;
    for (int i = 0; i < kPixelCount; ++i) {
        const int difference = mode == ImageMode::Binary
            ? int(a[i] >= 128) - int(b[i] >= 128)
            : int(a[i]) - int(b[i]);
        sum += metric == Metric::Euclidean ? difference * difference : std::abs(difference);
    }
    return metric == Metric::Euclidean ? std::sqrt(sum) : sum;
}

} // namespace

std::optional<Pixels> Normalize(const std::uint8_t* ink, int width, int height)
{
    if (ink == nullptr || width <= 0 || height <= 0)
        return std::nullopt;

    int minX = width;
    int minY = height;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (ink[y * width + x] != 0) {
                minX = std::min(minX, x);
                minY = std::min(minY, y);
                maxX = std::max(maxX, x);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (maxX < 0)
        return std::nullopt;

    const int sourceWidth = maxX - minX + 1;
    const int sourceHeight = maxY - minY + 1;
    const double scale = double(kInkBoxSide) / std::max(sourceWidth, sourceHeight);
    const int outputWidth = std::max(1, int(std::lround(sourceWidth * scale)));
    const int outputHeight = std::max(1, int(std::lround(sourceHeight * scale)));
    const int offsetX = (kImageSide - outputWidth) / 2;
    const int offsetY = (kImageSide - outputHeight) / 2;
    const auto* crop = ink + minY * width + minX;

    Pixels result{};
    for (int y = 0; y < outputHeight; ++y) {
        for (int x = 0; x < outputWidth; ++x) {
            result[(offsetY + y) * kImageSide + offsetX + x] = AverageInk(crop, width,
                double(x * sourceWidth) / outputWidth,
                double(y * sourceHeight) / outputHeight,
                double((x + 1) * sourceWidth) / outputWidth,
                double((y + 1) * sourceHeight) / outputHeight);
        }
    }
    return result;
}

namespace {

bool ReadRows(std::istream& input, std::vector<Sample>& samples, std::string& error)
{
    std::vector<Sample> loaded;
    std::string row;
    std::size_t line = 0;
    while (std::getline(input, row)) {
        ++line;
        if (!row.empty() && row.back() == '\r')
            row.pop_back();
        if (row.empty())
            continue;

        Sample sample{};
        if (!ParseRow(row, sample)) {
            error = "Invalid CSV at line " + std::to_string(line)
                + ". Expected a digit and 784 pixel values.";
            return false;
        }
        loaded.push_back(sample);
    }
    if (input.bad() || !input.eof()) {
        error = "Could not finish reading the dataset.";
        return false;
    }

    samples = std::move(loaded);
    error.clear();
    return true;
}

bool ReadRevision(const std::string& path, DatasetRevision& revision,
    mode_t& permissions, std::string& error)
{
    struct stat info;
    if (lstat(path.c_str(), &info) != 0) {
        if (errno == ENOENT) {
            revision.contents.reset();
            return true;
        }
        error = "Cannot access dataset. Check the path and its permissions.";
        return false;
    }
    if (!S_ISREG(info.st_mode)) {
        error = "Choose a regular dataset file.";
        return false;
    }
    permissions = info.st_mode & 0777;

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        error = "Cannot open dataset. Check the file and its read permissions.";
        return false;
    }
    std::string contents;
    char buffer[8192];
    while (input.read(buffer, sizeof(buffer)) || input.gcount() > 0)
        contents.append(buffer, static_cast<std::size_t>(input.gcount()));
    if (input.bad() || !input.eof()) {
        error = "Could not finish reading the dataset.";
        return false;
    }
    revision.contents = std::move(contents);
    return true;
}

} // namespace

bool ReadDataset(const std::string& path, std::vector<Sample>& samples, std::string& error)
{
    std::ifstream input(path);
    if (!input) {
        error = "Cannot open dataset. Check the file and its read permissions.";
        return false;
    }
    return ReadRows(input, samples, error);
}

bool ReadEditableDataset(const std::string& path, bool allowMissing,
    std::vector<Sample>& samples, DatasetRevision& revision, std::string& error)
{
    DatasetRevision loaded;
    mode_t permissions = 0;
    if (!ReadRevision(path, loaded, permissions, error))
        return false;
    if (!loaded.contents && !allowMissing) {
        error = "Dataset file no longer exists.";
        return false;
    }

    std::istringstream input(loaded.contents.value_or(""));
    if (!ReadRows(input, samples, error))
        return false;
    revision = std::move(loaded);
    error.clear();
    return true;
}

bool SaveDataset(const std::string& path, const std::vector<Sample>& samples,
    DatasetRevision& revision, std::string& error)
{
    std::ostringstream serialized;
    for (const auto& sample : samples) {
        if (sample.label < 0 || sample.label >= kLabelCount) {
            error = "Choose a digit from 0 to 9.";
            return false;
        }
        serialized << sample.label;
        for (const auto pixel : sample.pixels)
            serialized << ',' << int(pixel);
        serialized << '\n';
    }
    std::string contents = serialized.str();

    // Check before writing and again immediately before replacing the file.
    mode_t permissions = 0;
    auto revisionMatches = [&] {
        DatasetRevision current;
        if (!ReadRevision(path, current, permissions, error))
            return false;
        if (current.contents != revision.contents) {
            error = "Dataset changed on disk. Reopen it before editing again.";
            return false;
        }
        return true;
    };
    if (!revisionMatches())
        return false;
    if (revision.contents && access(path.c_str(), W_OK) != 0) {
        error = "Dataset is read-only. Check its write permissions.";
        return false;
    }

    const auto slash = path.find_last_of('/');
    std::string temporary = (slash == std::string::npos ? "" : path.substr(0, slash + 1))
        + ".digitknn-XXXXXX";
    const int fd = mkstemp(temporary.data());
    if (fd < 0) {
        error = "Cannot create a temporary file. Check the dataset folder.";
        return false;
    }

    std::FILE* output = fdopen(fd, "wb");
    bool written = false;
    if (output != nullptr) {
        written = std::fwrite(contents.data(), 1, contents.size(), output) == contents.size()
            && std::fflush(output) == 0 && fsync(fd) == 0;
        if (std::fclose(output) != 0)
            written = false;
    } else {
        close(fd);
    }

    bool saved = false;
    if (!written) {
        error = "Could not write the dataset. Check the disk and try again.";
    } else if (revisionMatches()) {
        if ((revision.contents && chmod(temporary.c_str(), permissions) != 0)
            || std::rename(temporary.c_str(), path.c_str()) != 0) {
            error = "Could not replace the dataset. Check the file and folder permissions.";
        } else {
            saved = true;
        }
    }
    if (!saved) {
        unlink(temporary.c_str());
        return false;
    }

    revision.contents = std::move(contents);
    error.clear();
    return true;
}

std::optional<Prediction> Predict(const std::vector<Sample>& samples,
    const Pixels& query, std::size_t k, Metric metric, Voting voting, ImageMode mode)
{
    if (k == 0 || k > samples.size())
        return std::nullopt;

    std::vector<Neighbor> neighbors;
    neighbors.reserve(samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto& sample = samples[i];
        if (sample.label < 0 || sample.label >= kLabelCount)
            return std::nullopt;
        neighbors.push_back({i, sample.label, Distance(query, sample.pixels, metric, mode)});
    }
    std::partial_sort(neighbors.begin(), neighbors.begin() + k, neighbors.end(),
        [](const Neighbor& a, const Neighbor& b) {
            if (a.distance != b.distance)
                return a.distance < b.distance;
            return a.index < b.index;
        });
    neighbors.resize(k);

    const bool exactOnly = voting == Voting::Weighted && neighbors.front().distance == 0;
    std::array<double, kLabelCount> scores{};
    std::array<double, kLabelCount> distances{};
    std::array<std::size_t, kLabelCount> votes{};
    std::size_t totalVotes = 0;
    double totalScore = 0;
    for (const auto& neighbor : neighbors) {
        if (exactOnly && neighbor.distance != 0)
            break;
        const double weight = voting == Voting::Weighted && !exactOnly
            ? 1.0 / neighbor.distance : 1.0;
        scores[neighbor.label] += weight;
        distances[neighbor.label] += neighbor.distance;
        ++votes[neighbor.label];
        ++totalVotes;
        totalScore += weight;
    }

    int best = 0;
    for (int label = 1; label < kLabelCount; ++label) {
        if (scores[label] > scores[best]
            || (scores[label] == scores[best] && distances[label] < distances[best])) {
            best = label;
        }
    }
    return Prediction{best, votes[best], totalVotes, scores[best] / totalScore,
        std::move(neighbors)};
}

} // namespace digits
