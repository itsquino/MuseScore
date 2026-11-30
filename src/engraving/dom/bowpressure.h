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

#pragma once

#include "line.h"

namespace mu::engraving {
class BowPressure;

//---------------------------------------------------------
//   @@ BowPressureSegment
//---------------------------------------------------------

class BowPressureSegment final : public LineSegment
{
    OBJECT_ALLOCATOR(engraving, BowPressureSegment)
    DECLARE_CLASSOF(ElementType::BOW_PRESSURE_SEGMENT)

public:
    BowPressureSegment(BowPressure* sp);

    BowPressureSegment* clone() const override { return new BowPressureSegment(*this); }

    BowPressure* bowPressure() const { return toBowPressure(spanner()); }

    PropertyDelegate resolvePropertyDelegate(Pid) const override;

    // 0 to 1 along the bow pressure, by ticks
    double startFraction() const;
    double endFraction() const;
    bool containsApex() const;

    double drawnLength() const;
    PointF apexOffset() const;

    int gripsCount() const override;
    std::vector<PointF> gripsPositions(const EditData& = EditData()) const override;

    struct LayoutData : public EngravingItem::LayoutData {
        PolygonF slice;
    };
    DECLARE_LAYOUTDATA_METHODS(BowPressureSegment)

private:
    void startDragGrip(EditData&) override;
    void dragGrip(EditData&) override;
    void dragApexHeight(double dy);
    void dragApexPosition(double dx);
};

//---------------------------------------------------------
//   BowPressure
//---------------------------------------------------------

class BowPressure final : public SLine
{
    OBJECT_ALLOCATOR(engraving, BowPressure)
    DECLARE_CLASSOF(ElementType::BOW_PRESSURE)

public:
    BowPressure(DummyParent* parent);
    ~BowPressure();

    BowPressure* clone() const override { return new BowPressure(*this); }
    void setOwnershipParent(EngravingObject*) = delete;

    Anchor anchor() const override { return Anchor::SEGMENT; }

    LineSegment* createLineSegment() override;
    PointF linePos(Grip grip, System** system) const override;

    PropertyValue getProperty(Pid propertyId) const override;
    bool setProperty(Pid propertyId, const PropertyValue&) override;
    PropertyValue propertyDefault(Pid) const override;

    Spatium apexHeight() const { return m_apexHeight; }
    void setApexHeight(Spatium height) { m_apexHeight = height; }

    double apexPosition() const { return m_apexPosition; }
    void setApexPosition(double position) { m_apexPosition = position; }

    double tickFraction(const Fraction& tick) const;
    Spatium depthAt(double fraction) const;

protected:
    Sid defaultPosSid() const override;

private:
    Spatium m_apexHeight;
    double m_apexPosition;
};
} // namespace mu::engraving
