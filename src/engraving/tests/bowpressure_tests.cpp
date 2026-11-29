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

#include <algorithm>
#include <cmath>
#include <memory>

#include <gtest/gtest.h>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/bowpressure.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/system.h"
#include "engraving/dom/textline.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/flip.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/rendering/iscorerenderer.h"
#include "engraving/rendering/single/singlerenderer.h"

#include "utils/scorerw.h"

using namespace mu;
using namespace mu::engraving;

class Engraving_BowPressureTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_score = compat::ScoreAccess::createMasterScore(nullptr);
        m_bowPressure = Factory::createBowPressure(m_score->dummy());
    }

    void TearDown() override
    {
        delete m_bowPressure;
        delete m_score;
    }

    MasterScore* m_score = nullptr;
    BowPressure* m_bowPressure = nullptr;
};

TEST_F(Engraving_BowPressureTests, writeReadApexHeightAndPosition)
{
    // [GIVEN] A bow pressure with a non-default apex height and position
    const Spatium height(2.5);
    const double position = 0.2;
    m_bowPressure->setApexHeight(height);
    m_bowPressure->setApexPosition(position);

    // [WHEN] It is written and read back
    std::unique_ptr<EngravingItem> readItem(ScoreRW::writeReadElement(m_bowPressure));
    ASSERT_TRUE(readItem);
    ASSERT_TRUE(readItem->isBowPressure());
    const BowPressure* readBowPressure = toBowPressure(readItem.get());

    // [THEN] The copy has the same values
    EXPECT_EQ(readBowPressure->apexHeight(), height);
    EXPECT_DOUBLE_EQ(readBowPressure->apexPosition(), position);
}

static const String BOW_PRESSURE_DATA_DIR(u"bowpressure_data/");

class Engraving_BowPressureScoreTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // 16 bars of whole notes over several systems, with a saved bow pressure on bars 3 and 4
        m_score = ScoreRW::readScore(BOW_PRESSURE_DATA_DIR + u"bowpressure.mscx");
        ASSERT_TRUE(m_score);

        const Measure* firstMeasure = m_score->firstMeasure();
        ASSERT_TRUE(firstMeasure);

        m_bowPressure = addBowPressure(firstMeasure->tick(), firstMeasure->endTick());
        ASSERT_FALSE(m_bowPressure->segmentsEmpty());
    }

    void TearDown() override
    {
        delete m_score;
    }

    BowPressure* addBowPressure(const Fraction& startTick, const Fraction& endTick)
    {
        BowPressure* bowPressure = Factory::createBowPressure(m_score->dummy());
        addSpanner(bowPressure, startTick, endTick);
        return bowPressure;
    }

    TextLine* addTextLine(const Fraction& startTick, const Fraction& endTick)
    {
        TextLine* textLine = Factory::createTextLine(m_score->dummy());
        textLine->setBeginText(u"S.T.");
        addSpanner(textLine, startTick, endTick);
        return textLine;
    }

    void addSpanner(Spanner* spanner, const Fraction& startTick, const Fraction& endTick)
    {
        spanner->setTrack(0);
        spanner->setTrack2(0);
        spanner->setTick(startTick);
        spanner->setTick2(endTick);

        m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
        m_score->undoAddElement(spanner);
        m_score->endCmd();
    }

    static RectF placedBox(const Spanner* spanner)
    {
        const SpannerSegment* segment = spanner->frontSegment();
        return segment->shape().translated(segment->pos()).bbox();
    }

    static BowPressureSegment* frontSegment(BowPressure* bowPressure)
    {
        return toBowPressureSegment(bowPressure->frontSegment());
    }

    static void dragGrip(BowPressureSegment* segment, Grip grip, const PointF& delta)
    {
        // the drag functions are private in BowPressureSegment
        EngravingItem* item = segment;
        Score* score = segment->score();

        EditData ed(nullptr);
        ed.curGrip = grip;
        ed.evtDelta = delta;

        score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
        item->startEdit(ed); // needed for undo
        item->startDragGrip(ed);
        item->dragGrip(ed);
        item->endDragGrip(ed);
        score->endCmd();
    }

    MasterScore* m_score = nullptr;
    BowPressure* m_bowPressure = nullptr; // over the first bar
};

TEST_F(Engraving_BowPressureScoreTests, layoutBuildsTriangleFromApexHeightAndPosition)
{
    // [GIVEN] The fixture's bow pressure
    const BowPressureSegment* segment = frontSegment(m_bowPressure);
    const double width = segment->drawnLength();
    auto expectSlice = [this, segment, width](double position) {
        const double height = segment->absoluteFromSpatium(m_bowPressure->apexHeight());
        const PolygonF& slice = segment->ldata()->slice;
        ASSERT_EQ(slice.size(), 5u);
        // the tip is slice[3]; the other points are the top corners
        EXPECT_DOUBLE_EQ(slice[3].x(), width * position);
        EXPECT_DOUBLE_EQ(slice[3].y(), height);
        for (int i : { 0, 1, 2, 4 }) {
            EXPECT_DOUBLE_EQ(slice[i].y(), 0.0);
            EXPECT_DOUBLE_EQ(slice[i].x(), i == 1 || i == 2 ? width : 0.0);
        }
        EXPECT_EQ(segment->ldata()->bbox(), slice.boundingRect());
    };

    // [THEN] The tip is in the middle, at full height
    expectSlice(0.5);

    // [WHEN] The apex height and position change
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    m_bowPressure->undoChangeProperty(Pid::BOW_PRESSURE_APEX_HEIGHT, Spatium(3.0));
    m_bowPressure->undoChangeProperty(Pid::BOW_PRESSURE_APEX_POSITION, 0.25);
    m_score->endCmd();

    // [THEN] The tip and the bbox follow
    expectSlice(0.25);
}

TEST_F(Engraving_BowPressureScoreTests, dragApertureGripChangesApexHeightAndPosition)
{
    // [GIVEN] The fixture's bow pressure
    BowPressureSegment* segment = frontSegment(m_bowPressure);
    const double sp = segment->spatium();
    const double width = segment->pos2().x();
    ASSERT_GT(width, sp);
    const Spatium heightBefore = m_bowPressure->apexHeight();
    const double positionBefore = m_bowPressure->apexPosition();

    // [THEN] It has an apex grip, on the tip
    ASSERT_EQ(segment->gripsCount(), 4);
    auto expectGripOnTip = [segment]() {
        const PointF grip = segment->gripsPositions()[int(Grip::APERTURE)];
        const PointF tip = segment->pagePos() + segment->ldata()->slice[3];
        EXPECT_DOUBLE_EQ(grip.x(), tip.x());
        EXPECT_DOUBLE_EQ(grip.y(), tip.y());
    };
    expectGripOnTip();

    // [WHEN] The apex grip is dragged 1 sp down and a quarter of the width right
    dragGrip(segment, Grip::APERTURE, PointF(width * 0.25, sp));

    // [THEN] The height grows by 1 sp
    const Spatium draggedHeight = m_bowPressure->apexHeight();
    EXPECT_DOUBLE_EQ(draggedHeight.val(), heightBefore.val() + 1.0);
    // [THEN] The position grows by 0.25
    const double draggedPosition = m_bowPressure->apexPosition();
    EXPECT_DOUBLE_EQ(draggedPosition, positionBefore + 0.25);
    // [THEN] The grip is still on the tip
    expectGripOnTip();

    // [WHEN] Undo
    m_score->undoRedo(true, nullptr);
    // [THEN] Both values are restored in one step
    EXPECT_EQ(m_bowPressure->apexHeight(), heightBefore);
    EXPECT_DOUBLE_EQ(m_bowPressure->apexPosition(), positionBefore);

    // [WHEN] Redo
    m_score->undoRedo(false, nullptr);
    // [THEN] Both values are dragged again
    EXPECT_EQ(m_bowPressure->apexHeight(), draggedHeight);
    EXPECT_DOUBLE_EQ(m_bowPressure->apexPosition(), draggedPosition);
}

TEST_F(Engraving_BowPressureScoreTests, dragApertureGripStaysWithinLimits)
{
    // [GIVEN] The fixture's bow pressure
    BowPressureSegment* segment = frontSegment(m_bowPressure);
    const double sp = segment->spatium();
    const double width = segment->pos2().x();

    // [WHEN] The apex grip is dragged far up
    dragGrip(segment, Grip::APERTURE, PointF(0.0, -(m_bowPressure->apexHeight().val() + 1.0) * sp));
    // [THEN] The height stops at 0.1 sp
    EXPECT_DOUBLE_EQ(m_bowPressure->apexHeight().val(), 0.1);

    // [WHEN] It is dragged far right
    dragGrip(segment, Grip::APERTURE, PointF(width * 10.0, 0.0));
    // [THEN] The position stops at 1
    EXPECT_DOUBLE_EQ(m_bowPressure->apexPosition(), 1.0);

    // [WHEN] It is dragged far left
    dragGrip(segment, Grip::APERTURE, PointF(-width * 10.0, 0.0));
    // [THEN] The position stops at 0
    EXPECT_DOUBLE_EQ(m_bowPressure->apexPosition(), 0.0);
}

TEST_F(Engraving_BowPressureScoreTests, triangleIsSlicedAtSystemBreaks)
{
    // [GIVEN] A bow pressure over the whole score, across several systems
    BowPressure* bowPressure = addBowPressure(m_score->firstMeasure()->tick(), m_score->lastMeasure()->endTick());
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    bowPressure->undoChangeProperty(Pid::BOW_PRESSURE_APEX_POSITION, 0.3);
    m_score->endCmd();
    const std::vector<SpannerSegment*>& segments = bowPressure->spannerSegments();
    ASSERT_GT(segments.size(), 1u);

    // [THEN] The segments cover the whole length
    EXPECT_DOUBLE_EQ(toBowPressureSegment(segments.front())->startFraction(), 0.0);
    EXPECT_DOUBLE_EQ(toBowPressureSegment(segments.back())->endFraction(), 1.0);

    int segmentsWithApex = 0;
    for (size_t i = 0; i < segments.size(); ++i) {
        const BowPressureSegment* segment = toBowPressureSegment(segments[i]);
        const PolygonF& slice = segment->ldata()->slice;
        segmentsWithApex += segment->containsApex() ? 1 : 0;

        // [THEN] Each segment has a valid bbox
        EXPECT_TRUE(segment->ldata()->bbox().isValid());

        // [THEN] Only the segment with the apex has a fifth point
        EXPECT_EQ(slice.size(), segment->containsApex() ? 5u : 4u);

        if (i + 1 < segments.size()) {
            // [THEN] Each slice ends as deep as the next one starts
            const BowPressureSegment* next = toBowPressureSegment(segments[i + 1]);
            EXPECT_DOUBLE_EQ(segment->endFraction(), next->startFraction());
            EXPECT_DOUBLE_EQ(slice[2].y(), next->ldata()->slice.back().y());
        }
    }
    EXPECT_EQ(segmentsWithApex, 1);

    // [THEN] The triangle ends at a point on both sides
    EXPECT_DOUBLE_EQ(segments.front()->ldata()->bbox().top(), 0.0);
    EXPECT_DOUBLE_EQ(toBowPressureSegment(segments.front())->ldata()->slice.back().y(), 0.0);
    EXPECT_DOUBLE_EQ(toBowPressureSegment(segments.back())->ldata()->slice[2].y(), 0.0);
}

TEST_F(Engraving_BowPressureScoreTests, apexOnSystemBreakIsTheCornerOfBothSegments)
{
    // [GIVEN] A bow pressure over the whole score, with the apex on the first system break
    BowPressure* bowPressure = addBowPressure(m_score->firstMeasure()->tick(), m_score->lastMeasure()->endTick());
    const std::vector<SpannerSegment*>& segments = bowPressure->spannerSegments();
    ASSERT_GT(segments.size(), 1u);
    const double breakFraction = toBowPressureSegment(segments.front())->endFraction();
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    bowPressure->undoChangeProperty(Pid::BOW_PRESSURE_APEX_POSITION, breakFraction);
    m_score->endCmd();

    const BowPressureSegment* before = toBowPressureSegment(segments[0]);
    const BowPressureSegment* after = toBowPressureSegment(segments[1]);
    const double apexDepth = before->absoluteFromSpatium(bowPressure->apexHeight());

    // [THEN] Both segments have the apex grip
    EXPECT_TRUE(before->containsApex());
    EXPECT_TRUE(after->containsApex());
    EXPECT_EQ(before->gripsCount(), 4);
    EXPECT_EQ(after->gripsCount(), 4);

    // [THEN] Neither slice has a fifth point; their shared corner is at full depth
    EXPECT_EQ(before->ldata()->slice.size(), 4u);
    EXPECT_EQ(after->ldata()->slice.size(), 4u);
    EXPECT_DOUBLE_EQ(before->ldata()->slice[2].y(), apexDepth);
    EXPECT_DOUBLE_EQ(after->ldata()->slice.back().y(), apexDepth);
}

TEST_F(Engraving_BowPressureScoreTests, withoutAutoplaceTheTriangleStaysOutOfTheStaff)
{
    // [GIVEN] The fixture's bow pressure, above the staff at the default height, with autoplace off
    BowPressureSegment* segment = frontSegment(m_bowPressure);
    ASSERT_TRUE(m_bowPressure->placeAbove());
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    segment->undoChangeProperty(Pid::AUTOPLACE, false);
    m_score->endCmd();
    const double staffTop = segment->system()->staff(segment->staffIdx())->y();
    const double sp = segment->spatium();

    // [THEN] Its tip is 1 sp above the top staff line, the default offset
    EXPECT_NEAR(segment->pos().y() + segment->ldata()->bbox().bottom(), staffTop - sp, 1e-9);
}

TEST_F(Engraving_BowPressureScoreTests, zeroLengthBowPressureShowsTheWholeTriangle)
{
    // [GIVEN] A zero-length bow pressure, with the apex at its start
    const Fraction tick = m_score->firstMeasure()->nextMeasure()->tick();
    BowPressure* bowPressure = addBowPressure(tick, tick);
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    bowPressure->undoChangeProperty(Pid::BOW_PRESSURE_APEX_POSITION, 0.0);
    m_score->endCmd();
    ASSERT_FALSE(bowPressure->segmentsEmpty());
    const BowPressureSegment* segment = frontSegment(bowPressure);

    // [THEN] Its segment shows the whole triangle
    EXPECT_DOUBLE_EQ(segment->startFraction(), 0.0);
    EXPECT_DOUBLE_EQ(segment->endFraction(), 1.0);
    EXPECT_DOUBLE_EQ(segment->ldata()->bbox().height(), segment->absoluteFromSpatium(bowPressure->apexHeight()));

    // [THEN] Every grip position is finite
    for (const PointF& grip : segment->gripsPositions()) {
        EXPECT_TRUE(std::isfinite(grip.x()) && std::isfinite(grip.y()));
    }
}

TEST_F(Engraving_BowPressureScoreTests, movedBowPressureDraggedIntoAPaletteKeepsTheMinimumWidthNotTheMove)
{
    // [GIVEN] The fixture's bow pressure, moved by the user, so it is copied with its segment
    BowPressureSegment* segment = frontSegment(m_bowPressure);
    const double sp = segment->spatium();
    segment->setOffset(PointF(0.0, -sp));
    ASSERT_TRUE(m_bowPressure->isUserModified());

    // [WHEN] It is dragged into a palette, which lays it out on its own
    std::unique_ptr<MasterScore> palette(compat::ScoreAccess::createMasterScore(nullptr));
    PointF dragOffset;
    Fraction duration;
    std::unique_ptr<EngravingItem> cell(EngravingItem::readMimeData(palette.get(), m_bowPressure->mimeData(PointF()),
                                                                    &dragOffset, &duration));
    ASSERT_TRUE(cell && cell->isBowPressure());
    rendering::single::SingleRenderer().layoutItem(cell.get());

    // [THEN] The cell's triangle is at least 1 sp wide, as in the score
    const SpannerSegment* cellSegment = toBowPressure(cell.get())->frontSegment();
    EXPECT_GE(cellSegment->ldata()->bbox().width(), cellSegment->spatium());

    // [THEN] The move is gone, so the cell is drawn in place and adds bow pressures at their default position
    EXPECT_EQ(cellSegment->offset(), PointF());
}

TEST_F(Engraving_BowPressureScoreTests, bowPressureSavedInAScoreFileIsRead)
{
    // [GIVEN] The bow pressure saved in the fixture's score, which starts on bar 3
    const Measure* bar3 = m_score->firstMeasure()->nextMeasure()->nextMeasure();
    const auto found = m_score->spanner().find(bar3->tick().ticks());
    ASSERT_NE(found, m_score->spanner().end());
    ASSERT_TRUE(found->second->isBowPressure());
    const BowPressure* saved = toBowPressure(found->second);

    // [THEN] It has the saved length, apex height and apex position
    EXPECT_EQ(saved->tick2(), bar3->nextMeasure()->endTick());
    EXPECT_EQ(saved->apexHeight(), Spatium(3.0));
    EXPECT_DOUBLE_EQ(saved->apexPosition(), 0.25);
}

TEST_F(Engraving_BowPressureScoreTests, flipHorizontallyMirrorsTheApexPosition)
{
    // [GIVEN] The fixture's bow pressure, selected, with the apex a quarter of the way in
    m_bowPressure->setApexPosition(0.25);
    m_score->select(frontSegment(m_bowPressure));

    // [WHEN] It is flipped horizontally
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    Flip::flipHorizontally(m_score->transactionManager()->currentOrDummyTransaction(), m_score);
    m_score->endCmd();

    // [THEN] The apex is a quarter of the way from the end
    EXPECT_DOUBLE_EQ(m_bowPressure->apexPosition(), 0.75);
}

TEST_F(Engraving_BowPressureScoreTests, rangeDeleteShortensAPartlyCoveredBowPressure)
{
    // [GIVEN] A bow pressure over bars 1 and 2
    Measure* bar1 = m_score->firstMeasure();
    Measure* bar2 = bar1->nextMeasure();
    BowPressure* bowPressure = addBowPressure(bar1->tick(), bar2->endTick());

    // [WHEN] Bar 2 is range-deleted
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    m_score->select(bar2, SelectType::RANGE, 0);
    m_score->cmdDeleteSelection();
    m_score->endCmd();

    // [THEN] It ends where bar 2 starts
    EXPECT_EQ(bowPressure->tick(), bar1->tick());
    EXPECT_EQ(bowPressure->tick2(), bar2->tick());
}

TEST_F(Engraving_BowPressureScoreTests, layoutOfOnlyTheLineSurvivesASystemWithoutMeasures)
{
    // [GIVEN] A horizontal frame with a line break before bar 5, alone on its system
    Measure* bar3 = m_score->firstMeasure()->nextMeasure()->nextMeasure();
    Measure* bar5 = bar3->nextMeasure()->nextMeasure();
    Measure* bar8 = bar5->nextMeasure()->nextMeasure()->nextMeasure();
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    MeasureBase* frame = m_score->insertBox(ElementType::HBOX, bar5);
    LayoutBreak* lineBreak = Factory::createLayoutBreak(frame);
    lineBreak->setLayoutBreakType(LayoutBreakType::LINE);
    lineBreak->setTrack(0);
    m_score->undoAddElement(lineBreak);
    m_score->endCmd();
    const System* frameSystem = frame->system();
    ASSERT_TRUE(frameSystem && !frameSystem->firstMeasure());

    // [GIVEN] A bow pressure over bars 3 to 8, across that system
    BowPressure* bowPressure = addBowPressure(bar3->tick(), bar8->endTick());

    // [WHEN] Only the line is laid out, as Shift+Right or dragging an end grip to another system does
    EngravingItem* item = bowPressure;
    m_score->renderer()->layoutItem(item);

    // [THEN] Its segment on the frame's system shows the whole triangle, with a valid bbox
    const std::vector<SpannerSegment*>& segments = bowPressure->spannerSegments();
    auto onFrameSystem = [frameSystem](const SpannerSegment* segment) { return segment->system() == frameSystem; };
    const auto found = std::find_if(segments.begin(), segments.end(), onFrameSystem);
    ASSERT_NE(found, segments.end());
    const BowPressureSegment* segment = toBowPressureSegment(*found);
    EXPECT_DOUBLE_EQ(segment->startFraction(), 0.0);
    EXPECT_DOUBLE_EQ(segment->endFraction(), 1.0);
    EXPECT_TRUE(segment->ldata()->bbox().isValid());
}

TEST_F(Engraving_BowPressureScoreTests, textLineOverTheSameNotesKeepsClearAboveTheBowPressure)
{
    // [GIVEN] A text line added after the fixture's bow pressure over bar 1
    const Measure* bar1 = m_score->firstMeasure();
    const TextLine* textLineAfter = addTextLine(bar1->tick(), bar1->endTick());

    // [GIVEN] A text line and then a bow pressure over bar 2
    const Measure* bar2 = bar1->nextMeasure();
    const TextLine* textLineBefore = addTextLine(bar2->tick(), bar2->endTick());
    const BowPressure* bowPressure = addBowPressure(bar2->tick(), bar2->endTick());

    // [THEN] In either order the text line sits clear above the bow pressure
    auto expectAbove = [](const Spanner* text, const Spanner* bow) {
        const RectF textBox = placedBox(text);
        const RectF bowBox = placedBox(bow);
        EXPECT_FALSE(textBox.intersects(bowBox));
        EXPECT_LE(textBox.bottom(), bowBox.top());
    };
    expectAbove(textLineAfter, m_bowPressure);
    expectAbove(textLineBefore, bowPressure);

    // [WHEN] The first bow pressure is moved up onto its text line, as a drag would leave it
    BowPressureSegment* segment = frontSegment(m_bowPressure);
    const PointF ontoTextLine(0.0, placedBox(textLineAfter).center().y() - placedBox(m_bowPressure).center().y());
    m_score->startCmd(TranslatableString::untranslatable("Engraving bow pressure tests"));
    segment->undoChangeProperty(Pid::OFFSET, segment->offset() + ontoTextLine);
    m_score->endCmd();

    // [THEN] The text line has given way
    expectAbove(textLineAfter, m_bowPressure);
}
