import QtQuick 2.0
import QtQml 2.1
import "."
import "platform"

Item {
    id: root
    anchors {
        left: (parent)? parent.left : undefined
        right: (parent)? parent.right : undefined
    }
    // the line above the chart (title or last value), the chart, and one or two lines of x labels
    height: (titleLine.visible ? titleLine.height : 0) + graphHeight + styler.themePaddingSmall
            + xLabelSize.height * (doubleAxisXLables ? 2 : 1) + styler.themePaddingSmall

    signal clicked

    property alias clickEnabled: backgroundArea.enabled
    property string graphTitle: ""
    property int line: 1
    property int bar: 2
    property int graphType: line
    property bool timeSeries: true
    property real barDuration: 0.0
    property var dataPoints;

    property alias axisX: _axisXobject
    Axis {
        id: _axisXobject
        mask: "hh:mm"
        grid: 4
    }

    property alias axisY: _axisYobject
    Axis {
        id: _axisYobject
        mask: "%1"
        units: "%"
        grid: 4
    }

    property real lastValue: 0.0
    property real lastY: 0.0
    property real lastZ: 0.0
    // average of the values above 0, drawn as a line with its value when showAverage is set
    property real average: 0.0
    property bool showAverage: false
    property bool showLastValue: true
    property bool showGrid: true
    // a shaded band between two values, such as a recommended range; none when bandHigh is not above bandLow
    property real bandLow: 0
    property real bandHigh: 0
    property color bandColor: "transparent"
    // bars this tall, centered on their value, instead of bars from the axis (0)
    property real barHeight: 0
    // with barHeight: a band of this color behind the bars at each grid value with a label
    property color rowColor: "transparent"

    property var valueConverter
    property bool valueTotal: false

    property int graphHeight: 250
    property int graphWidth: canvas.width / canvas.stepX
    property bool doubleAxisXLables: false

    property bool scale: false
    property color axisColor: styler.themeHighlightColor
    property color defaultColor: styler.themeHighlightColor
    property color lineColor: defaultColor
    property var colorMap:[]
    // Colors of the second (points[i].z, above y) and third (points[i].a, above z) stacked value of a bar
    property color secondColor: styler.themeSecondaryHighlightColor
    property color thirdColor: Qt.lighter(styler.themeSecondaryHighlightColor, 1.6)

    property real lineWidth: 3

    property real minY: 0 //Always 0
    property real maxY: 0
    property real suggestedMaxY: 0
    // a dashed line at a goal value; none at 0
    property real goalValue: 0
    property color goalColor: styler.chartGoalColor

    property int minX: 0
    property int maxX: 0
    property int duration: 0
    property real range: 0.0

    property var points: []
    onPointsChanged: {
        noData = (points.length == 0);
    }
    property bool noData: true

    onWidthChanged: {
        calculateLineWidth();
    }

    function getColor(value) {
        var ret = defaultColor;

        for (var i = 0; i <colorMap.length; i++) {
            if (value <= colorMap[i].limit) {
                ret = colorMap[i].color;
                break;
            }
        }
        return ret;
    }

    function calculateLineWidth() {
        var lastX = 0;
        barDuration = duration;

        points.forEach(function(point) {
            if (((point.x - lastX) > 0) && ((point.x - lastX) < barDuration)) {
                barDuration = (point.x - lastX)
            }
            lastX = point.x;
        });
    }

    function setPoints(data) {
        if (!data) return;

        dataPoints = data;

        var pointMaxY = 0;
        var sum = 0;
        var count = 0;
        if (data.length > 0) {
            minX = data[0].x;
            maxX = data[data.length-1].x;
            duration = maxX - minX;
        }
        data.forEach(function(point) {
            // a stacked bar counts as a whole
            var value = point.y + (point.z || 0) + (point.a || 0);
            if (value > pointMaxY) {
                pointMaxY = value
            }
            if (value > 0) {
                sum += value;
                count++;
            }
        });
        average = count ? sum / count : 0;
        points = data;

        suggestedMaxY = pointMaxY * 1.20
        if (scale) {
            maxY = suggestedMaxY;
        }
        doubleAxisXLables = ((maxX - minX) > 129600); // 1,5 days

        calculateLineWidth();

        canvas.requestPaint();
    }

    function createYLabel(value) {
        var v = value;
        if (valueConverter) {
            v = valueConverter(value);
        }
        return axisY.mask.arg(v);
    }

    function createXLabel(value) {
        var d = new Date(value*1000);
        return Qt.formatDateTime(d, axisX.mask);
    }

    Column {
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }

        LabelPL {
            id: titleLine
            width: parent.width
            text: graphTitle
            wrapMode: Text.Wrap
            visible: graphTitle !== "" || (!noData && !showAverage && showLastValue)

            LabelPL {
                id: labelLastValue
                anchors {
                    right: parent.right
                }
                wrapMode: Text.Wrap
                // the average line shows its value instead
                visible: !noData && !showAverage && showLastValue
            }
        }

        // a line of the x labels, hidden: its height
        LabelPL {
            id: xLabelSize
            visible: false
            text: "0"
            font.pixelSize: styler.themeFontSizeSmall
        }

        // the y labels, hidden: the label area on the left is as wide as the widest one
        Column {
            id: yLabelsSize
            visible: false
            Repeater {
                model: noData ? 0 : (axisY.grid + 1)
                delegate: LabelPL {
                    text: createYLabel( (maxY-minY)/axisY.grid * index + minY)
                    font.pixelSize: styler.themeFontSizeSmall
                }
            }
        }

        Item {
            width: parent.width - x
            x: yLabelsSize.width + 2 * styler.themePaddingSmall
            height: graphHeight

            MouseArea {
                id: backgroundArea
                anchors.fill: parent
                onClicked: {
                    root.clicked();
                }
            }

            Repeater {
                model: noData ? 0 : (axisY.grid + 1)
                delegate: LabelPL {
                    text: createYLabel( (maxY-minY)/axisY.grid * index + minY)
                    width: yLabelsSize.width
                    wrapMode: Text.NoWrap
                    horizontalAlignment: Text.AlignRight
                    font.pixelSize: styler.themeFontSizeSmall
                    opacity: 0.7
                    anchors {
                        top: (index == axisY.grid) ? parent.top : undefined
                        bottom: (index == axisY.grid) ? undefined : parent.bottom
                        bottomMargin: (index) ? parent.height / axisY.grid * index - height/2 : 0
                        right: parent.left
                        rightMargin: styler.themePaddingSmall
                    }
                }
            }

            // without time series: one label under each bar
            Repeater {
                model: noData ? 0 : (timeSeries ? axisX.grid + 1 : points.length)
                delegate: LabelPL {
                    property int point: timeSeries ? Math.round((index / axisX.grid ) * (points.length - 1)) : index

                    // the labels of removed points are evaluated once more when the chart gets fewer points
                    text: points[point] ? createXLabel(points[point].x) : ""
                    font.pixelSize: styler.themeFontSizeSmall
                    opacity: 0.7

                    anchors {
                        top: parent.bottom
                        topMargin: styler.themePaddingSmall
                        left: (timeSeries && index == axisX.grid) ? undefined : parent.left
                        right: (timeSeries && index == axisX.grid) ? parent.right : undefined
                        leftMargin: timeSeries ? ((index) ? (parent.width / axisX.grid * index - width/2) : 0)
                                               : parent.width / points.length * (index + 0.5) - width / 2
                    }
                    LabelPL {
                        anchors {
                            top: parent.bottom
                            horizontalCenter: parent.horizontalCenter
                        }
                        text: points[point] ? Qt.formatDate(new Date(points[point].x * 1000), "ddd") : ""
                        font.pixelSize: styler.themeFontSizeSmall
                        visible: doubleAxisXLables
                    }
                }
            }

            Canvas {
                id: canvas
                anchors {
                    fill: parent
                    //leftMargin: Theme.paddingSmall
                    //rightMargin: Theme.paddingSmall
                }

                //renderTarget: Canvas.FramebufferObject
                //renderStrategy: Canvas.Threaded

                property real stepX: lineWidth
                property real stepY: (maxY-minY)/(height-2)

                function drawGrid(ctx) {
                    ctx.save();

                    ctx.lineWidth = 1;
                    ctx.strokeStyle = axisColor;
                    ctx.globalAlpha = 0.4;
                    for (var i = 0; i <= axisY.grid; i++) {
                        ctx.beginPath();
                        ctx.moveTo(0, height/axisY.grid * i);
                        ctx.lineTo(width, height/axisY.grid * i);
                        ctx.stroke();
                    }

                    ctx.restore();
                }

                //TODO: allow multiple lines to be drawn
                function drawPoints(ctx, points) {
                }

                onPaint: {
                    var ctx = canvas.getContext("2d");
                    ctx.globalCompositeOperation = "source-over";
                    ctx.clearRect(0,0,width,height);

                    range = (duration > 0) ? width / duration : 0;

                    var end = points.length;

                    if (end > 0 && showGrid) {
                        drawGrid(ctx);
                    }

                    if (end > 0 && bandHigh > bandLow) {
                        ctx.fillStyle = bandColor;
                        ctx.fillRect(0, height - (bandHigh - minY) / stepY, width, (bandHigh - bandLow) / stepY);
                    }

                    if (end > 0 && barHeight > 0) {
                        ctx.fillStyle = rowColor;
                        for (var row = 0; row <= axisY.grid; row++) {
                            var rowValue = minY + (maxY - minY) / axisY.grid * row;
                            if (createYLabel(rowValue) === "") {
                                continue;
                            }
                            var rowTop = height - (rowValue + barHeight / 2 - minY) / stepY;
                            ctx.fillRect(0, rowTop, width, barHeight / stepY);
                        }
                    }

                    ctx.save()

                    //ctx.globalAlpha = 0.8;

                    //PGZ
                    if (graphType == bar && !timeSeries) {
                        // one slot per point, with a gap between the bars
                        stepX = width / end;
                        lineWidth = stepX * 0.6;
                    } else if (graphType == bar) {
                        lineWidth = (duration > 0) ? range * barDuration : width / 10;
                    } else {
                        stepX = width / end;
                    }

                    ctx.lineWidth = lineWidth;
                    ctx.beginPath();
                    var x = stepX / 2;
                    if (!timeSeries && graphType == line) {
                        x = -stepX;
                    }

                    var valueSum = 0;
                    for (var i = 0; i < end; i++) {
                        ctx.strokeStyle = getColor(points[i].y);
                        valueSum += points[i].y;

                        lastY = points[i].y;
                        if (timeSeries) {
                            x = (points[i].x  - minX) * range;
                        }

                        var y = height - Math.floor((points[i].y - minY) / stepY) - 1;
                        if (graphType == line) {
                            if (i === 0) {
                                ctx.moveTo(x, y);
                            } else {
                                ctx.lineTo(x, y);
                            }
                        } else if (graphType == bar) {
                            // a value below minY still gets a short bar, so that it does not look like a missing day
                            if (points[i].y > 0 && points[i].y < minY) {
                                y = height - 3;
                            }
                            var bottom = height;
                            if (barHeight > 0) {
                                y = height - Math.floor((points[i].y + barHeight / 2 - minY) / stepY) - 1;
                                bottom = height - Math.floor((points[i].y - barHeight / 2 - minY) / stepY) - 1;
                            }
                            ctx.beginPath();
                            ctx.moveTo(x, y);
                            ctx.lineTo(x, bottom);

                            if (typeof points[i].z !== 'undefined') {
                                var z = height - Math.floor((points[i].z + points[i].y)  / stepY) - 1;
                                lastZ = points[i].z;

                                ctx.stroke();
                                ctx.strokeStyle = secondColor;
                                ctx.beginPath();
                                ctx.moveTo(x, z);
                                ctx.lineTo(x, y);
                                ctx.stroke();
                                if (typeof points[i].a !== 'undefined' && points[i].a > 0) {
                                    var a = height - Math.floor((points[i].a + points[i].z + points[i].y) / stepY) - 1;
                                    ctx.strokeStyle = thirdColor;
                                    ctx.beginPath();
                                    ctx.moveTo(x, a);
                                    ctx.lineTo(x, z);
                                    ctx.stroke();
                                }
                                ctx.strokeStyle = lineColor;
                                ctx.beginPath();
                            }
                        }

                        if (!timeSeries) {
                            x+=stepX; //point[i].x can be used for grid title
                        }
                        if (graphType != line) {
                            ctx.stroke();
                        }
                    }
                    // One stroke for the whole line: a stroke for each point draws the path again from the start
                    if (graphType == line) {
                        ctx.stroke();
                    }

                    ctx.restore();

                    if (end > 0 && goalValue !== 0 && goalValue > minY && goalValue <= maxY) {
                        var goalY = Math.round(height - (goalValue - minY) / stepY) + 0.5;
                        ctx.save();
                        ctx.strokeStyle = goalColor;
                        ctx.lineWidth = 2;
                        ctx.beginPath();
                        for (var dash = 0; dash < width; dash += 8) {
                            ctx.moveTo(dash, goalY);
                            ctx.lineTo(Math.min(dash + 5, width), goalY);
                        }
                        ctx.stroke();
                        ctx.restore();
                    }

                    if (end > 0) {
                        lastValue = valueSum;
                        if (!root.valueTotal) {
                            lastValue = points[end-1].y;
                            if (typeof points[end-1].z !== 'undefined') {
                                lastValue += points[end-1].z
                            }
                            if (typeof points[end-1].a !== 'undefined') {
                                lastValue += points[end-1].a
                            }
                        }
                        if (lastValue) {
                            labelLastValue.text = root.createYLabel(lastValue)+root.axisY.units;
                        }
                    }
                }
            }

            Item {
                id: averageLine
                visible: showAverage && !noData && average > minY
                width: parent.width
                height: 2
                y: Math.round(parent.height - (average - minY) / (maxY - minY) * parent.height - height / 2)

                // dashed line
                Row {
                    width: parent.width
                    clip: true
                    spacing: 3

                    Repeater {
                        model: Math.ceil(averageLine.width / 5)

                        Rectangle {
                            width: 2
                            height: averageLine.height
                            color: styler.chartAverageColor
                        }
                    }
                }

                Rectangle {
                    anchors.right: parent.right
                    // below the line when there is no room above it
                    y: averageLine.y < height ? averageLine.height : -height
                    width: averageLabel.width + 2 * styler.themePaddingSmall
                    height: averageLabel.height
                    color: styler.chartLabelBackgroundColor

                    LabelPL {
                        id: averageLabel
                        anchors.centerIn: parent
                        text: qsTr("Avg. %1 %2").arg(createYLabel(average)).arg(axisY.units)
                        color: styler.chartAverageColor
                        font.pixelSize: styler.themeFontSizeExtraSmall
                        font.bold: true
                    }
                }
            }

            Text {
                id: textNoData
                anchors.centerIn: parent
                color: axisColor
                text: qsTr("No data");
                visible: noData
            }
        }
    }
}
