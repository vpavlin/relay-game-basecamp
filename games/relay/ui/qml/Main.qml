// Relay: a seeded beam-routing puzzle on gamekit. You're a node operator on the mesh: spin the
// wire tiles to build a path from the source to every receiver, then send. A sent signal travels
// the wiring you built; light every receiver and the level's work is queued for digestion (proof
// of work). Solve enough digested chunks to win, then claim an RLN membership with the game.
//
// The view draws; relay_core runs the rules, the loop, the record, the proof of work and the
// check. GameShell.qml (vendored from gamekit) does the rest: start and end screens, the frame
// loop, pause and give-up, the side panel's common lines. The board is drawn from each frame's
// picture (board, rots, interference, sinksLit); a click queues a rotation, Enter/Space sends.

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Logos.Theme
import Logos.Controls

GameShell {
    id: root
    width: 900
    height: 640
    coreName: "relay_core"
    title: "Relay"
    unitName: "chunks"
    blurb: "You're a node operator on the mesh. Each level is a grid of wire tiles made from the game seed: click a tile to turn it, building a path from the source (S) to every receiver (R). Press Enter to send - the signal travels the wiring you built. Light every receiver and the level's work is queued for digestion (proof of work); a send that lights nothing burns level time. From level 4, interference tiles turn on their own, so the moment you send matters. Digest enough chunks to win, then claim an RLN membership with the game."
    help: "Click a tile to turn it - Enter/Space send - P pause - Esc give up"
    panelWidth: 300
    inputFn: function () { const c = root.pendingCell; const s = root.pendingSend; root.pendingCell = -1; root.pendingSend = false; return { cell: c, send: s } }
    keyFn: function (e, down) {
        if (!down) return false
        if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) { root.pendingSend = true; return true }
        return false
    }

    readonly property color cLine: tok(pal.borderHairline, "#2a332d")
    readonly property color cAccent: tok(pal.primary, "#ff7a3d")
    readonly property color cWire: "#7cc96a"
    readonly property color cWireOff: "#4a5a4d"
    readonly property color cSource: "#ffd25a"
    readonly property color cSink: "#7cc9ff"
    readonly property color cSinkLit: "#5fbf7f"
    readonly property color cInterf: "#e0605a"

    property int pendingCell: -1
    property bool pendingSend: false
    readonly property var st: root.fr && root.fr.stats ? root.fr.stats : ({})
    readonly property var board: root.fr && root.fr.board ? root.fr.board : []
    readonly property var rots: root.fr && root.fr.rots ? root.fr.rots : []
    readonly property var interf: root.fr && root.fr.interference ? root.fr.interference : []
    readonly property var sinksLit: root.fr && root.fr.sinksLit ? root.fr.sinksLit : []

    readonly property int gw: 9
    readonly property int gh: 7
    // kind index -> number of wire arms (for drawing), matching relay.h
    function arms(kind) { return [0, 2, 2, 3, 4, 1, 1, 0][kind] || 0 }

    Item {
        id: board
        readonly property real cell: Math.max(8, Math.floor(Math.min(root.stage.width / root.gw, root.stage.height / root.gh)))
        width: root.gw * cell
        height: root.gh * cell
        anchors.centerIn: parent

        Canvas {
            id: grid
            anchors.fill: parent
            onPaint: {
                const c = getContext("2d")
                c.reset()
                const s = board.cell
                c.strokeStyle = root.cLine
                c.lineWidth = 1
                for (let x = 0; x <= root.gw; x++) { c.beginPath(); c.moveTo(x * s, 0); c.lineTo(x * s, root.gh * s); c.stroke() }
                for (let y = 0; y <= root.gh; y++) { c.beginPath(); c.moveTo(0, y * s); c.lineTo(root.gw * s, y * s); c.stroke() }
            }
            onWidthChanged: requestPaint()
        }
        Canvas {
            id: wires
            anchors.fill: parent
            onPaint: {
                const c = getContext("2d")
                c.reset()
                const s = board.cell, b = root.board, r = root.rots, itf = root.interf, lit = root.sinksLit
                const cx = function (i) { return (i % root.gw) * s + s / 2 }
                const cy = function (i) { return Math.floor(i / root.gw) * s + s / 2 }
                // wire arms for each cell, lit if connected
                for (let i = 0; i < b.length; i++) {
                    const kind = b[i], rot = r[i] || 0, isInterf = itf[i]
                    const connected = kind >= 1 && kind <= 4 && (lit.indexOf(i) >= 0)
                    const col = kind === 5 ? root.cSource : (kind === 6 ? (lit.some(function (j) { return j === i }) ? root.cSinkLit : root.cSink) : (isInterf ? root.cInterf : (connected ? root.cWire : root.cWireOff)))
                    if (kind === 0) continue
                    c.strokeStyle = col
                    c.lineWidth = Math.max(2, s * 0.12)
                    c.lineCap = "round"
                    // arms in unrotated space, rotated by rot*90deg clockwise
                    const dirs = [[0, -1], [1, 0], [0, 1], [-1, 0]] // up right down left
                    const n = root.arms(kind)
                    // draw the arms this kind has at rotation 0
                    const armAt = function (kind) {
                        if (kind === 1) return [0, 2]      // straight: up down
                        if (kind === 2) return [0, 1]     // elbow: up right
                        if (kind === 3) return [0, 1, 2]  // tee: up right down
                        if (kind === 4) return [0, 1, 2, 3] // cross
                        if (kind === 5 || kind === 6) return [1] // source/sink: right
                        return []
                    }
                    const arms = armAt(kind)
                    for (const a of arms) {
                        const ra = (a + rot) % 4
                        const d = dirs[ra]
                        c.beginPath()
                        c.moveTo(cx(i), cy(i))
                        c.lineTo(cx(i) + d[0] * s * 0.5, cy(i) + d[1] * s * 0.5)
                        c.stroke()
                    }
                    // node dot
                    c.fillStyle = col
                    c.beginPath(); c.arc(cx(i), cy(i), s * 0.1, 0, Math.PI * 2); c.fill()
                }
            }
            onWidthChanged: requestPaint()
        }
        // click targets: one per cell
        Repeater {
            model: root.gw * root.gh
            delegate: MouseArea {
                id: ma
                required property int index
                width: board.cell; height: board.cell
                x: (index % root.gw) * board.cell
                y: Math.floor(index / root.gw) * board.cell
                enabled: root.screen === "play" && !root.paused
                onClicked: { root.pendingCell = index; root.pendingSend = false; wires.requestPaint() }
                cursorShape: Qt.PointingHandCursor
            }
        }
    }

    onFrame: function (f) { wires.requestPaint() }

    panel: [
        Text { text: "Digested work"; color: root.cSub; font.pixelSize: 13 },
        Rectangle {
            Layout.fillWidth: true; height: 14; radius: 7; color: root.cLine
            Rectangle { height: parent.height; radius: 7; color: root.cOk; width: parent.width * Math.min(1, (root.st.digested || 0) / Math.max(1, root.st.goal || 1)) }
        },
        Text { text: (root.st.digested || 0) + " / " + (root.st.goal || "?") + " chunks"; color: root.cText; font.pixelSize: 14 },
        Text { text: "Carrying: " + (root.st.stomach || 0) + " / " + (root.st.maxStomach || 0) + " chunks to digest" + (root.proofs.digesting ? "  (digesting...)" : ""); color: root.cSub; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true },
        Text { text: "Level " + (root.st.level || 1) + "  -  receivers lit " + (root.sinksLit.length) + "  -  wasted sends " + (root.st.wasted || 0); color: root.cSub; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true },
        Text { text: "Level time left: " + Math.max(0, Math.round((root.st.levelTicksLeft || 0) / 30)) + " s"; color: root.cFaint; font.pixelSize: 12 },
        Text {
            text: (root.st.level || 1) >= 4 ? "Interference is live: tiles turn on their own." : ""
            visible: text !== ""; color: root.cInterf; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
        },
        Text { text: "Time " + (root.fr ? root.fr.seconds : 0) + " s  -  a win needs at least " + Math.round((root.st.minSeconds || 0)) + " s"; color: root.cFaint; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true },
        Text { text: "S source  R receiver  -  click tiles to build the path, then Enter to send"; color: root.cFaint; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true }
    ]
}
