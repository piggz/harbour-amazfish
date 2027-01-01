import QtQuick 2.0
import org.SfietKonstantin.weatherfish 1.0
import uk.co.piggz.amazfish 1.0
import QtQuick.Layouts 1.1
import "../components/"
import "../components/platform"

PagePL {
    id: page
    title: "Amazfish"

    function unpairAccepted() {
        DaemonInterfaceInstance.disconnect();
        DaemonInterfaceInstance.unpair()
        AmazfishConfig.pairedAddress = "";
        AmazfishConfig.pairedName = "";
        AmazfishConfig.pairedType = "";
    }

    pageMenu: PageMenuPL {
        //        PageMenuItemPL {
        //            text: qsTr("Test Icons")
        //            onClicked: app.pages.push(Qt.resolvedUrl("TestIconsPage.qml"))
        //        }
        PageMenuItemPL {
            text: qsTr("Pair with watch")
            onClicked: {
                if (AmazfishConfig.pairedAddress) {
                    var obj = app.pages.push(Qt.resolvedUrl("UnpairDeviceDialog.qml"));
                    obj.acceptDestination = Qt.resolvedUrl("PairDevicePage.qml");
                    obj.accepted.connect(unpairAccepted);
                } else {
                    app.pages.push(Qt.resolvedUrl("PairDevicePage.qml"));
                }
            }
        }

        PageMenuItemPL {
            text: qsTr("Settings")
            onClicked: app.pages.push(Qt.resolvedUrl("Settings-menu.qml"))
        }

        PageMenuItemPL {
            visible: AmazfishConfig.pairedAddress
            enabled: !_connecting
            text: _disconnected ? qsTr("Connect to watch") : qsTr("Disconnect from watch")
            onClicked: {
                if (_disconnected) {
                    DaemonInterfaceInstance.connectToDevice();
                } else {
                    DaemonInterfaceInstance.disconnect();
                }
            }
        }

        PageMenuItemPL {
            id: btnSystemdEnable
            text: qsTr("Enable service on boot")
            visible: serviceEnabledState == false && (ENABLE_SYSTEMD === "YES")

            onClicked: {
                systemdManager.enableService();
            }
        }
    }

    GridLayout {
        id: pageGrid
        width: parent.width
        anchors.margins: styler.themePaddingSmall

        columns: 3
        columnSpacing: 0
        rowSpacing: 0

        property double colMulti: pageGrid.width / pageGrid.columns

        function prefWidth(item){
            return colMulti * item.Layout.columnSpan
        }

        //========== Busy Notification Row ==========

        Row {
            id: rowUpdateOperation
            Layout.preferredHeight: styler.themeIconSizeMedium
            Layout.fillWidth: true
            Layout.columnSpan: 3
            spacing: styler.themePaddingSmall
            visible: DaemonInterfaceInstance.operationRunning

            LabelPL {
                id: lblLastMessage
                text: _lastMessage
                color: styler.themeSecondaryHighlightColor
                font.pixelSize: styler.themeFontSizeMedium
                truncMode: truncModes.fade
                width: pageGrid.width - styler.themeIconSizeMedium - styler.themeIconSizeLarge - (3 * styler.themePaddingSmall)
            }

            LabelPL {
                id: lblProgress
                x: 10
                anchors.leftMargin: 5
                horizontalAlignment: Text.AlignLeft
                color: styler.themeSecondaryHighlightColor
                font.pixelSize: styler.themeFontSizeMedium
                width: styler.themeIconSizeLarge
                text: _percentText
            }

            BusyIndicatorSmallPL {
                y: 2
                running: DaemonInterfaceInstance.operationRunning
                Layout.alignment: Qt.AlignRight
                anchors.rightMargin: 2
                width: styler.themeIconSizeMedium
            }
        }

        //========== Device Row ==========

        // in a box like the tiles
        Rectangle {
            Layout.preferredHeight: Math.max(styler.themeIconSizeMedium, deviceColumn.height)
                                    + 2 * styler.themePaddingMedium
            Layout.fillWidth: true
            Layout.columnSpan: 3
            radius: styler.surfaceRadius
            color: deviceMouse.pressed ? Qt.rgba(pressTint.r, pressTint.g, pressTint.b, 0.3) : styler.surfaceColor
            border.color: styler.surfaceBorderColor

            readonly property color pressTint: styler.themeSecondaryHighlightColor

            // a shortcut for the menu items: pair without a watch, connect when not connected
            MouseArea {
                id: deviceMouse
                anchors.fill: parent
                enabled: !AmazfishConfig.pairedAddress || _disconnected
                onClicked: {
                    if (!AmazfishConfig.pairedAddress) {
                        app.pages.push(Qt.resolvedUrl("PairDevicePage.qml"));
                    } else {
                        DaemonInterfaceInstance.connectToDevice();
                    }
                }
            }

            Row {
                anchors.fill: parent
                anchors.margins: styler.themePaddingMedium

                Column {
                    id: deviceColumn
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - (2 * styler.themeIconSizeMedium + 2 * styler.themePaddingSmall)

                    LabelPL {
                        id: pairedNameLabel
                        width: parent.width
                        text: AmazfishConfig.pairedAddress ? AmazfishConfig.pairedName : qsTr("No watch paired")
                        color: styler.themePrimaryColor
                        font.pixelSize: styler.themeFontSizeLarge
                        truncMode: truncModes.fade
                    }

                    LabelPL {
                        width: parent.width
                        // the same states as the two icons on the right
                        text: !AmazfishConfig.pairedAddress ? qsTr("Tap to pair a watch")
                            : _authenticated ? qsTr("Connected")
                            : _connected ? qsTr("Authenticating...")
                            : _connecting ? qsTr("Connecting...")
                            : qsTr("Not connected, tap to connect")
                        color: styler.themeSecondaryColor
                        font.pixelSize: styler.themeFontSizeSmall
                        truncMode: truncModes.fade
                    }
                }

                IconPL {
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: styler.iconBluetooth
                    iconHeight: styler.themeIconSizeMedium
                    visible: _connected || _authenticated || _connecting
                    BusyIndicatorSmallPL {
                        visible: _connecting
                        running: visible
                        anchors.centerIn: parent
                    }
                }

                IconPL {
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: styler.iconWatch
                    iconHeight: styler.themeIconSizeMedium
                    visible: _authenticated || _connected
                    BusyIndicatorSmallPL {
                        visible: _connected
                        running: visible
                        anchors.centerIn: parent
                    }
                }
            }
        }

        //========== Tiles ==========

        StepsTile {
            visible: supportsFeatureRefresh(Amazfish.FEATURE_STEPS)
            Layout.rowSpan: 2
            Layout.columnSpan: 2
            stepCount: _InfoSteps
            stepGoal: AmazfishConfig.profileFitnessGoal

            onClicked: {
                app.pages.push(Qt.resolvedUrl("StepsPage.qml"))
            }
        }

        Tile {
            id: sleepTile
            text: qsTr("Sleep")
            visible: supportsDataRefresh(Amazfish.TYPE_SLEEP)
            iconSource: "../page-icons/icon-page-sleep.png"

            onClicked: {
                app.pages.push(Qt.resolvedUrl("SleepPage.qml"))
            }
        }

        Tile {
            text: qsTr("Heartrate")
            visible: supportsDataRefresh(Amazfish.TYPE_HEART_RATE)

            iconSource: "../page-icons/icon-page-heartrate.png"
            value: qsTr("%1 bpm").arg(_InfoHeartrate)
            actionItem: IconButtonPL {
                iconName: styler.iconRefresh
                iconHeight: styler.themeIconSizeMedium
                iconWidth: iconHeight

                anchors.fill: parent

                onClicked: {
                    console.log("Request manual HR");
                    DaemonInterfaceInstance.requestManualHeartrate();
                }
            }

            onClicked: {
                app.pages.push(Qt.resolvedUrl("HeartratePage.qml"))
            }
        }

        Tile {
            id: sportsTile
            text: qsTr("Sports, 7 days")
            visible: supportsFeatureRefresh(Amazfish.FEATURE_ACTIVITY)

            iconSource: "../page-icons/icon-page-sport.png"

            onClicked: {
                app.pages.push(Qt.resolvedUrl("SportsSummaryPage.qml"))
            }
        }

        PAITile {
            id: paiTile
            visible: supportsDataRefresh(Amazfish.TYPE_PAI)
            Layout.rowSpan: 2
            Layout.columnSpan: 2

            onClicked: {
                app.pages.push(Qt.resolvedUrl("PaiDataPage.qml"))
            }
        }

        Tile {
            text: qsTr("SpO₂")
            visible: supportsDataRefresh(Amazfish.TYPE_SPO2)

            iconSource: "../page-icons/icon-page-spo2.png"
            value: qsTr("%1%").arg(_InfoSpo2)

            onClicked: {
                app.pages.push(Qt.resolvedUrl("Spo2DataPage.qml"))
            }
        }

        Tile {
            id: stressTile
            text: qsTr("Stress")
            visible: supportsDataRefresh(Amazfish.TYPE_STRESS)
            iconSource: "../page-icons/icon-page-stress.png"

            onClicked: {
                app.pages.push(Qt.resolvedUrl("StressDataPage.qml"))
            }
        }

        Tile {
            text: qsTr("Data")

            iconSource: "../page-icons/icon-page-data.png"

            onClicked: {
                app.pages.push(Qt.resolvedUrl("AnalysisPage.qml"))
            }
        }

        Tile {
            text: qsTr("Battery")
            iconSource: "../page-icons/icon-page-battery.png"
            value: _InfoBatteryPercent >= 0 ? qsTr("%1%").arg(_InfoBatteryPercent) : ""

            onClicked: {
                app.pages.push(Qt.resolvedUrl("BatteryPage.qml"))
            }
        }

        Tile {
            text: qsTr("Install File")
            visible: _authenticated && supportsFeatureRefresh(Amazfish.FEATURE_FILE_INSTALL)

            iconSource: "../page-icons/icon-page-install.png"

            onClicked: {
                app.pages.push(Qt.resolvedUrl("BipFirmwarePage.qml"))
            }
        }
        // }
    }

    Timer {
        id: tmrStartup
        running: false
        repeat: false
        interval: 500
        onTriggered: {
            // console.log("Start timer triggered");
            if (!AmazfishConfig.profileName) {
                app.pages.push(Qt.resolvedUrl("Settings-user.qml"))
            }
        }
    }

    onPageStatusActive: {
        tmrStartup.start();
        updatePAI();
        updateSleep();
        updateActivity();
        updateStress();
    }

    Component.onCompleted: {
        if (AmazfishConfig.profileName) {
            _refreshInformation();
        }
        start();
    }

    function start() {
        app.rootPage = page;
    }

    function updatePAI() {
        if (!supportsDataRefresh(Amazfish.TYPE_PAI)) {
            return;
        }
        paiTile.update();
    }

    // h:mm, as on the watch
    function hoursMinutes(minutes) {
        return Math.floor(minutes / 60) + ":" + ("0" + minutes % 60).slice(-2);
    }

    // last night: light, deep and REM sleep, as on the sleep page
    function updateSleep() {
        if (!supportsDataRefresh(Amazfish.TYPE_SLEEP)) {
            return;
        }
        var nights = dataSource.data(DataSource.SleepSummary, new Date());
        var night = nights.length > 0 ? nights[nights.length - 1] : null;
        var sleepMinutes = night ? Math.round((night.y + night.z + night.a) * 60) : 0;
        sleepTile.value = sleepMinutes > 0 ? hoursMinutes(sleepMinutes) : "";
    }

    // the time of the workouts of the last 7 days
    function updateActivity() {
        if (!supportsFeatureRefresh(Amazfish.FEATURE_ACTIVITY)) {
            return;
        }
        sportsTile.value = hoursMinutes(SportsModel.minutesLastDays(7));
    }

    // the latest measurement of today with its level, as on the stress page; 0 means not measured
    function updateStress() {
        if (!supportsDataRefresh(Amazfish.TYPE_STRESS)) {
            return;
        }
        var points = dataSource.data(DataSource.StressAuto, new Date());
        var stress = 0;
        for (var i = points.length - 1; i >= 0 && stress === 0; i--) {
            stress = points[i].y;
        }
        var level = stress >= 80 ? qsTr("High") : stress >= 60 ? qsTr("Moderate")
                  : stress >= 40 ? qsTr("Mild") : qsTr("Relaxed");
        stressTile.value = stress > 0 ? String(stress) : "";
        stressTile.text = stress > 0 ? qsTr("Stress - %1").arg(level) : qsTr("Stress");
    }
}
