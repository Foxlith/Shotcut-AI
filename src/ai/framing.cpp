/*
 * Copyright (c) 2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "framing.h"

#include <algorithm>
#include <cmath>

namespace Framing {

namespace {

// How much each sign of a subject counts.
constexpr double kMotionWeight = 3.0;
constexpr double kSkinWeight = 2.0;
constexpr double kDetailWeight = 1.0;
// A pixel moved when its gray level changed more than this (0-255).
constexpr int kMotionThreshold = 14;
// The mean change of gray level (0-255) that means another shot.
constexpr double kCutThreshold = 38.0;
// The window moves only when the subject is this far (0 to 1 of the width) ...
constexpr double kDeadZone = 0.06;
// ... and pans at most this much of the width per second.
constexpr double kMaxPanPerSecond = 0.22;

int grayOf(QRgb pixel)
{
    return (qRed(pixel) * 299 + qGreen(pixel) * 587 + qBlue(pixel) * 114) / 1000;
}

bool isSkin(QRgb pixel)
{
    // The usual YCbCr box for skin, of any complexion, in good light.
    const int r = qRed(pixel), g = qGreen(pixel), b = qBlue(pixel);
    const double y = 0.299 * r + 0.587 * g + 0.114 * b;
    const double cb = 128.0 - 0.168736 * r - 0.331264 * g + 0.5 * b;
    const double cr = 128.0 + 0.5 * r - 0.418688 * g - 0.081312 * b;
    return y > 40.0 && cb >= 77.0 && cb <= 127.0 && cr >= 133.0 && cr <= 173.0;
}

/// Makes the values add up to 1 (a distribution over the columns), or leaves zeros.
void normalize(QVector<double> &values)
{
    double sum = 0.0;
    for (double value : values)
        sum += value;
    if (sum <= 0.0)
        return;
    for (double &value : values)
        value /= sum;
}

QImage prepared(const QImage &image)
{
    return image.format() == QImage::Format_RGB32 ? image
                                                  : image.convertToFormat(QImage::Format_RGB32);
}

} // namespace

QVector<double> interest(const QImage &frame, const QImage &previous)
{
    const auto image = prepared(frame);
    const int width = image.width(), height = image.height();
    QVector<double> motion(width, 0.0), skin(width, 0.0), detail(width, 0.0);
    QImage before;
    if (!previous.isNull() && previous.size() == image.size())
        before = prepared(previous);
    for (int y = 0; y < height; ++y) {
        const auto *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        const auto *next = reinterpret_cast<const QRgb *>(
            image.constScanLine(qMin(y + 1, height - 1)));
        const auto *old = before.isNull() ? nullptr
                                          : reinterpret_cast<const QRgb *>(before.constScanLine(y));
        for (int x = 0; x < width; ++x) {
            const int gray = grayOf(line[x]);
            if (old) {
                const int change = std::abs(gray - grayOf(old[x]));
                if (change > kMotionThreshold)
                    motion[x] += change;
            }
            if (isSkin(line[x]))
                skin[x] += 1.0;
            const int right = grayOf(line[qMin(x + 1, width - 1)]);
            const int below = grayOf(next[x]);
            detail[x] += std::abs(right - gray) + std::abs(below - gray);
        }
    }
    normalize(motion);
    normalize(skin);
    normalize(detail);
    QVector<double> result(width, 0.0);
    for (int x = 0; x < width; ++x)
        result[x] = kMotionWeight * motion[x] + kSkinWeight * skin[x] + kDetailWeight * detail[x];
    return result;
}

bool isCut(const QImage &frame, const QImage &previous)
{
    if (previous.isNull() || previous.size() != frame.size())
        return false;
    const auto a = prepared(frame), b = prepared(previous);
    double total = 0.0;
    for (int y = 0; y < a.height(); ++y) {
        const auto *lineA = reinterpret_cast<const QRgb *>(a.constScanLine(y));
        const auto *lineB = reinterpret_cast<const QRgb *>(b.constScanLine(y));
        for (int x = 0; x < a.width(); ++x)
            total += std::abs(grayOf(lineA[x]) - grayOf(lineB[x]));
    }
    const double pixels = double(a.width()) * a.height();
    return pixels > 0 && total / pixels > kCutThreshold;
}

double bestCenter(const QVector<double> &columns, double window)
{
    const int width = columns.size();
    if (width == 0)
        return 0.5;
    const int span = qBound(1, int(std::lround(window * width)), width);
    if (span >= width)
        return 0.5;
    double total = 0.0;
    for (double value : columns)
        total += value;
    if (total <= 0.0)
        return 0.5;
    // The sum of each window, minus a small cost for leaving the center: with nothing
    // interesting the window stays in the middle.
    double sum = 0.0;
    for (int x = 0; x < span; ++x)
        sum += columns.at(x);
    double best = -1.0;
    int bestStart = (width - span) / 2;
    for (int start = 0;; ++start) {
        const double center = (start + span / 2.0) / width;
        const double score = sum / total - 0.15 * std::abs(center - 0.5);
        if (score > best + 1e-9) {
            best = score;
            bestStart = start;
        }
        if (start + span >= width)
            break;
        sum += columns.at(start + span) - columns.at(start);
    }
    // The subject in the middle of the window: its center of mass there.
    double mass = 0.0, moment = 0.0;
    for (int x = bestStart; x < bestStart + span; ++x) {
        mass += columns.at(x);
        moment += columns.at(x) * (x + 0.5);
    }
    const double half = span / 2.0 / width;
    const double center = mass > 0.0 ? moment / mass / width : (bestStart + span / 2.0) / width;
    return qBound(half, center, 1.0 - half);
}

Path follow(const QList<QImage> &frames, double window, double seconds)
{
    Path path;
    const double half = qBound(0.0, window, 1.0) / 2.0;
    auto clamp = [half](double center) { return qBound(half, center, 1.0 - half); };
    // Where the subject is in each frame.
    QList<double> targets;
    for (int i = 0; i < frames.size(); ++i) {
        const QImage previous = i > 0 ? frames.at(i - 1) : QImage();
        const bool cut = i > 0 && isCut(frames.at(i), previous);
        path.cuts << cut;
        // Motion across a cut is the cut itself, not a subject.
        targets << clamp(bestCenter(interest(frames.at(i), cut ? QImage() : previous), window));
    }
    // A median of three inside each shot takes away single wrong guesses.
    QList<double> steady = targets;
    for (int i = 0; i < targets.size(); ++i) {
        const bool hasBefore = i > 0 && !path.cuts.at(i);
        const bool hasAfter = i + 1 < targets.size() && !path.cuts.at(i + 1);
        if (hasBefore && hasAfter) {
            double values[3] = {targets.at(i - 1), targets.at(i), targets.at(i + 1)};
            std::sort(values, values + 3);
            steady[i] = values[1];
        }
    }
    // Then a calm camera: still inside the dead zone, a limited pan speed, a jump at a cut.
    const double maxStep = kMaxPanPerSecond * qMax(seconds, 0.01);
    double center = 0.5;
    for (int i = 0; i < steady.size(); ++i) {
        if (i == 0 || path.cuts.at(i)) {
            center = steady.at(i);
        } else {
            const double distance = steady.at(i) - center;
            if (std::abs(distance) > kDeadZone)
                center += qBound(-maxStep, distance, maxStep);
        }
        path.centers << clamp(center);
    }
    return path;
}

} // namespace Framing
