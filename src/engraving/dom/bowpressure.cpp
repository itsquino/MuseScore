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

#include "score.h"
#include "system.h"
#include "trill.h"

using namespace mu;
using namespace mu::engraving;

static const Spatium DEFAULT_APEX_HEIGHT(1.5);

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
    if (pid == Pid::PLACEMENT || pid == Pid::BOW_PRESSURE_APEX_HEIGHT) {
        return PropertyDelegate(spanner());
    }
    if (pid == Pid::PLACEMENT) {
        return PropertyDelegate(spanner());
    }
    return LineSegment::resolvePropertyDelegate(pid);
}

//---------------------------------------------------------
//   gripsCount
//---------------------------------------------------------

int BowPressureSegment::gripsCount() const
{
    return 4;
}

//---------------------------------------------------------
//   gripsPositions
//---------------------------------------------------------

std::vector<PointF> BowPressureSegment::gripsPositions(const EditData&) const
{
    const double x = std::max(pos2().x(), spatium()); // minimum size
    double y = pos2().y();
    PointF p(x, y);

    std::vector<PointF> grips(gripsCount());
    PointF pp(pagePos());
    grips[int(Grip::START)] = pp;
    grips[int(Grip::END)] = p + pp;
    grips[int(Grip::MIDDLE)] = p * .5 + pp;
    grips[int(Grip::APERTURE)] = p * .5 + pp;
    grips[int(Grip::APERTURE)].setY(grips[int(Grip::APERTURE)].y() + height());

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
