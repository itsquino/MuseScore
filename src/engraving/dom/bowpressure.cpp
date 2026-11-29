/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include "bowpressure.h"

#include <algorithm>

#include "../editing/elementeditdata.h"

#include "dummyparent.h"

#include "measure.h"
#include "score.h"
#include "system.h"
#include "trill.h"

using namespace mu;
using namespace mu::engraving;

static const Spatium DEFAULT_APEX_HEIGHT(1.5);
static const double DEFAULT_APEX_POSITION(0.5);

namespace mu::engraving {
//---------------------------------------------------------
//   BowPressureSegment
//---------------------------------------------------------

BowPressureSegment::BowPressureSegment(BowPressure* sp)
    : LineSegment(ElementType::BOW_PRESSURE_SEGMENT, sp, ElementFlag::MOVABLE | ElementFlag::ON_STAFF)
{
}

//---------------------------------------------------------
//   propertyDelegate
//---------------------------------------------------------

PropertyDelegate BowPressureSegment::resolvePropertyDelegate(Pid pid) const
{
    if (pid == Pid::PLACEMENT || pid == Pid::BOW_PRESSURE_APEX_HEIGHT || pid == Pid::BOW_PRESSURE_APEX_POSITION) {
        return PropertyDelegate(spanner());
    }
    return LineSegment::resolvePropertyDelegate(pid);
}

//---------------------------------------------------------
//   startFraction
//---------------------------------------------------------

double BowPressureSegment::startFraction() const
{
    // a system holding only a horizontal frame has no measure
    const Measure* measure = system() ? system()->firstMeasure() : nullptr;
    return measure ? bowPressure()->tickFraction(measure->tick()) : 0.0;
}

//---------------------------------------------------------
//   endFraction
//---------------------------------------------------------

double BowPressureSegment::endFraction() const
{
    const bool hasLength = bowPressure()->ticks() > Fraction(0, 1);
    const Measure* measure = system() ? system()->lastMeasure() : nullptr;
    return measure && hasLength ? bowPressure()->tickFraction(measure->endTick()) : 1.0;
}

//---------------------------------------------------------
//   containsApex
//---------------------------------------------------------

bool BowPressureSegment::containsApex() const
{
    const double position = bowPressure()->apexPosition();
    // inclusive, so an apex on a system break belongs to both segments
    return startFraction() <= position && position <= endFraction();
}

//---------------------------------------------------------
//   drawnLength
//---------------------------------------------------------

double BowPressureSegment::drawnLength() const
{
    return std::max(pos2().x(), spatium()); // minimum size
}

//---------------------------------------------------------
//   apexOffset
//---------------------------------------------------------

PointF BowPressureSegment::apexOffset() const
{
    const double span = endFraction() - startFraction();
    const double x = drawnLength() * (bowPressure()->apexPosition() - startFraction()) / span;
    return PointF(x, absoluteFromSpatium(bowPressure()->apexHeight()));
}

//---------------------------------------------------------
//   gripsCount
//---------------------------------------------------------

int BowPressureSegment::gripsCount() const
{
    return containsApex() ? 4 : 3;
}

//---------------------------------------------------------
//   gripsPositions
//---------------------------------------------------------

std::vector<PointF> BowPressureSegment::gripsPositions(const EditData&) const
{
    const PointF end(drawnLength(), pos2().y());
    const PointF pp(pagePos());
    std::vector<PointF> grips(gripsCount());
    grips[int(Grip::START)] = pp;
    grips[int(Grip::END)] = end + pp;
    grips[int(Grip::MIDDLE)] = end * .5 + pp;
    if (containsApex()) {
        grips[int(Grip::APERTURE)] = apexOffset() + pp;
    }
    return grips;
}

//---------------------------------------------------------
//   startDragGrip
//---------------------------------------------------------

void BowPressureSegment::startDragGrip(EditData& ed)
{
    LineSegment::startDragGrip(ed);
    ElementEditDataPtr eed = ed.getData(this);
    if (!eed) {
        return;
    }
    eed->pushProperty(Pid::BOW_PRESSURE_APEX_HEIGHT);
    eed->pushProperty(Pid::BOW_PRESSURE_APEX_POSITION);
}

//---------------------------------------------------------
//   dragGrip
//---------------------------------------------------------

void BowPressureSegment::dragGrip(EditData& ed)
{
    if (ed.curGrip != Grip::APERTURE) {
        LineSegment::dragGrip(ed);
        return;
    }
    dragApexHeight(ed.evtDelta.y());
    dragApexPosition(ed.evtDelta.x());
    triggerLayout();
}

//---------------------------------------------------------
//   dragApexHeight
//---------------------------------------------------------

void BowPressureSegment::dragApexHeight(double dy)
{
    const double newHeight = std::max(0.1, bowPressure()->apexHeight().val() + dy / spatium());
    bowPressure()->setApexHeight(Spatium(newHeight));
}

//---------------------------------------------------------
//   dragApexPosition
//---------------------------------------------------------

void BowPressureSegment::dragApexPosition(double dx)
{
    // keep the apex on this segment
    const double start = startFraction();
    const double end = endFraction();
    const double span = end - start;
    const double newPosition = std::clamp(bowPressure()->apexPosition() + dx * span / drawnLength(), start, end);
    bowPressure()->setApexPosition(newPosition);
}

//---------------------------------------------------------
//   bowPressureStyle
//---------------------------------------------------------

static const ElementStyle bowPressureStyle {
    { Sid::bowPressurePlacement,      Pid::PLACEMENT },
};

//---------------------------------------------------------
//   BowPressure
//---------------------------------------------------------

BowPressure::BowPressure(DummyParent* parent)
    : SLine(ElementType::BOW_PRESSURE, parent)
{
    initElementStyle(&bowPressureStyle);
    m_apexHeight = DEFAULT_APEX_HEIGHT;
    m_apexPosition = DEFAULT_APEX_POSITION;
}

//---------------------------------------------------------
//   ~BowPressure
//---------------------------------------------------------

BowPressure::~BowPressure()
{
}

//---------------------------------------------------------
//   bowPressureSegmentStyle
//---------------------------------------------------------

static const ElementStyle bowPressureSegmentStyle {
    { Sid::bowPressureMinDistance,    Pid::MIN_DISTANCE },
};

//---------------------------------------------------------
//   createLineSegment
//---------------------------------------------------------

LineSegment* BowPressure::createLineSegment()
{
    BowPressureSegment* seg = new BowPressureSegment(this);
    seg->setTrack(track());
    seg->setColor(lineColor());
    seg->initElementStyle(&bowPressureSegmentStyle);
    return seg;
}

//---------------------------------------------------------
//   linePos
//---------------------------------------------------------

PointF BowPressure::linePos(Grip grip, System** system) const
{
    return Trill::trillLinePos(this, grip, system);
}

//---------------------------------------------------------
//   getProperty
//---------------------------------------------------------

PropertyValue BowPressure::getProperty(Pid propertyId) const
{
    if (propertyId == Pid::BOW_PRESSURE_APEX_HEIGHT) {
        return m_apexHeight;
    }
    if (propertyId == Pid::BOW_PRESSURE_APEX_POSITION) {
        return m_apexPosition;
    }
    return SLine::getProperty(propertyId);
}

//---------------------------------------------------------
//   setProperty
//---------------------------------------------------------

bool BowPressure::setProperty(Pid propertyId, const PropertyValue& val)
{
    switch (propertyId) {
    case Pid::BOW_PRESSURE_APEX_HEIGHT:
        m_apexHeight = val.value<Spatium>();
        break;
    case Pid::BOW_PRESSURE_APEX_POSITION:
        m_apexPosition = val.toDouble();
        break;
    case Pid::COLOR:
        setColor(val.value<Color>());
        setLineColor(val.value<Color>());
        break;
    default:
        return SLine::setProperty(propertyId, val);
    }
    triggerLayout();
    return true;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

PropertyValue BowPressure::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::BOW_PRESSURE_APEX_HEIGHT:
        return DEFAULT_APEX_HEIGHT;
    case Pid::BOW_PRESSURE_APEX_POSITION:
        return DEFAULT_APEX_POSITION;
    case Pid::PLACEMENT:
        return style().styleV(Sid::bowPressurePlacement);
    default:
        return SLine::propertyDefault(propertyId);
    }
}

//---------------------------------------------------------
//   tickFraction
//---------------------------------------------------------

double BowPressure::tickFraction(const Fraction& tick) const
{
    if (ticks() <= Fraction(0, 1)) {
        return 0.0;
    }
    return (std::clamp(tick, this->tick(), tick2()) - this->tick()).toDouble() / ticks().toDouble();
}

//---------------------------------------------------------
//   depthAt
//---------------------------------------------------------

Spatium BowPressure::depthAt(double fraction) const
{
    const double ramp = fraction <= apexPosition()
                        ? (apexPosition() > 0.0 ? fraction / apexPosition() : 1.0)
                        : (1.0 - fraction) / (1.0 - apexPosition());
    return m_apexHeight * ramp;
}

//---------------------------------------------------------
//   defaultPosSid
//---------------------------------------------------------

Sid BowPressure::defaultPosSid() const
{
    return placeAbove() ? Sid::bowPressurePosAbove : Sid::bowPressurePosBelow;
}
} // namespace mu::engraving
