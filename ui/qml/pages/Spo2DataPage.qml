import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import "../components/"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("Blood Oxygen")

    property alias day: nav.day

    pageMenu: PageMenuPL {
        PageMenuItemPL {
            iconSource: styler.iconDownloadData !== undefined ? styler.iconDownloadData : ""
            text: qsTr("Download SpO₂")
            onClicked: DaemonInterfaceInstance.fetchData(Amazfish.TYPE_SPO2);
        }
    }

    Column {
        id: column
        x: styler.themeHorizontalPageMargin
        width: parent.width - 2 * x
        spacing: styler.themePaddingLarge

        LabelPL {
            id: lblValue
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            // the value the watch sent last, else the last stored reading of the days shown
            readonly property bool live: _InfoSpo2 > 0 && supportsDataRefresh(Amazfish.TYPE_SPO2)
            text: live ? qsTr("%1 %").arg(_InfoSpo2)
                       : normalChart.noData ? "-" : qsTr("%1 %").arg(Math.round(normalChart.lastValue))
            color: !live && normalChart.noData ? styler.themeSecondaryColor : styler.chartSpo2Color
            font.pixelSize: styler.themeFontSizeExtraLarge * 3
        }

        LabelPL {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            visible: !lblValue.live
            color: styler.themeSecondaryColor
            font.pixelSize: styler.themeFontSizeSmall
            text: normalChart.noData ? qsTr("No data") : qsTr("Last reading of these days")
        }

        DateNavigation {
            id: nav
            onBackward: {
                var d = new Date(day);
                d.setDate(day.getDate() - 1);
                day = d;
            }
            onForward: {
                var d = new Date(day);
                d.setDate(day.getDate() + 1);
                day = d;
            }
            onDayChanged: {
                updateGraphs();
            }
        }

        ChartCard {
            title: qsTr("Normal SpO₂")
            onClicked: normalChart.updateGraph(day)

            Graph {
                id: normalChart
                graphHeight: 300

                axisX.mask: "MM/dd"
                axisY.units: qsTr("%")
                type: DataSource.Spo2Normal
                graphType: bar
                timeSeries: false
                showAverage: true
                defaultColor: styler.chartSpo2Color

                minY: 80
                maxY: 100

                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateGraph(day);
                }
            }
        }

        ChartCard {
            title: qsTr("Sleep SpO₂")
            onClicked: sleepChart.updateGraph(day)

            Graph {
                id: sleepChart
                graphHeight: 300

                axisX.mask: "MM/dd"
                axisY.units: qsTr("%")
                type: DataSource.Spo2Sleep
                graphType: bar
                timeSeries: false
                showAverage: true
                defaultColor: styler.chartSpo2SleepColor

                minY: 80
                maxY: 100

                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateGraph(day);
                }
            }
        }
    }

    function updateGraphs() {
        normalChart.updateGraph(day);
        sleepChart.updateGraph(day);
    }

    Component.onCompleted: {
        day = new Date();
        updateGraphs();
    }
}
