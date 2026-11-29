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
import QtQuick

import Muse.Ui
import Muse.UiComponents
import MuseScore.PropertiesPanel

import "../../common"

Column {
    id: root

    required property BowPressureSettingsModel model

    property NavigationPanel navigationPanel: null
    property int navigationRowStart: 1

    objectName: "BowPressureSettings"

    spacing: 12

    function focusOnFirst() {
        heightSection.focusOnFirst()
    }

    SpinBoxPropertyView {
        id: heightSection
        titleText: qsTrc("propertiespanel", "Height")
        propertyItem: root.model ? root.model.height : null

        step: 0.1
        maxValue: 10
        minValue: 0.1
        decimals: 2

        navigationName: "Height"
        navigationPanel: root.navigationPanel
        navigationRowStart: root.navigationRowStart
    }
}
