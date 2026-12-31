import QtQuick 2.0
import uk.co.piggz.amazfish 1.0
import QtQuick.Layouts 1.1
import "../components/"
import "../components/platform"

PagePL {
    id: page
    title: qsTr("Steps")

    property alias day: nav.day    

    pageMenu: PageMenuPL {
        DownloadDataMenuItem{}
    }

    Column {
        id: column
        x: styler.themeHorizontalPageMargin
        width: parent.width - 2 * x
        anchors.top: parent.top
        anchors.margins: styler.themePaddingMedium

        LabelPL {
            id: lblStepsToday
            font.pixelSize: styler.themeFontSizeExtraLarge * 3
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            text: graphStepSummary.lastValue.toLocaleString()
            horizontalAlignment: Text.AlignHCenter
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
            title: qsTr("Steps")
            onClicked: graphStepSummary.updateGraph(day)

            Graph {
                id: graphStepSummary
                graphHeight: 300

                //: Format for day on the steps graph, the weekday is below it
                axisX.mask: qsTr("d")
                axisY.units: qsTr("Steps")
                type: DataSource.StepSummary
                graphType: bar
                timeSeries: false
                showAverage: true
                goalValue: AmazfishConfig.profileFitnessGoal

                // green on the days the goal was reached
                colorMap: [
                    {"limit": AmazfishConfig.profileFitnessGoal - 1, "color": styler.chartBelowGoalColor},
                ]
                defaultColor: styler.chartActiveColor

                minY: 0
                maxY: (2 * AmazfishConfig.profileFitnessGoal > suggestedMaxY)
                      ? 2 * AmazfishConfig.profileFitnessGoal
                      : Math.ceil(suggestedMaxY/1000)*1000

                valueConverter: function(value) {
                    return value.toFixed(0);
                }
                onClicked: {
                    updateGraph(day);
                }
            }

            ChartKey {
                items: [
                    { "color": styler.chartActiveColor, "label": qsTr("Goal reached") },
                    { "color": styler.chartBelowGoalColor, "label": qsTr("Below goal") },
                    { "color": styler.chartGoalColor, "label": qsTr("Daily goal"), "line": true },
                    { "color": styler.chartAverageColor, "label": qsTr("Average"), "line": true }
                ]
            }
        }
    }

    function updateGraphs() {
        graphStepSummary.updateGraph(day);
    }

    Component.onCompleted: {
        day = new Date();
        updateGraphs();
        _InfoSteps = parseInt(DaemonInterfaceInstance.information(Amazfish.INFO_STEPS), 10) || 0;
    }
}
