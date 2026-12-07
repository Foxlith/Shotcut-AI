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

#ifndef FRAMING_H
#define FRAMING_H

#include <QImage>
#include <QList>
#include <QVector>

/*!
  \namespace Framing
  \brief Where the subject of a shot is, to keep it inside a narrower frame (9:16).

  The frames are small pictures (about 192x108) taken at regular times of a clip. Without
  any vision model, the subject is what moves, what has the color of skin and, less, what
  has detail; the window of the new width that holds most of it wins, a little biased to
  the center. The path is then made calm, like a camera operator would: a dead zone, a
  limited pan speed and a jump only at a cut. Only needs Qt Gui, so it is tested without
  the application.
*/
namespace Framing {

/// How interesting each column of \a frame is (motion against \a previous, skin, detail).
QVector<double> interest(const QImage &frame, const QImage &previous);

/// Whether \a frame starts another shot after \a previous.
bool isCut(const QImage &frame, const QImage &previous);

/// The center (0 to 1 of the width) of the window of \a window (0 to 1 of the width) that
/// holds most of \a columns.
double bestCenter(const QVector<double> &columns, double window);

struct Path
{
    /// For each frame, the center of the window (0 to 1 of the width).
    QList<double> centers;
    /// For each frame, whether it starts another shot (the window jumps there).
    QList<bool> cuts;
};

/// The calm path of a window of \a window (0 to 1 of the width) over \a frames, taken
/// \a seconds apart.
Path follow(const QList<QImage> &frames, double window, double seconds);

} // namespace Framing

#endif // FRAMING_H
