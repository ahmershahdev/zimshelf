// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Canvas {
    id: art

    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.clearRect(0, 0, width, height)

        const unit = Math.min(width, height) / 340
        ctx.translate(width / 2, height / 2)
        ctx.scale(unit, unit)

        ctx.strokeStyle = "#3f5246"
        ctx.lineWidth = 1
        for (let grid = -160; grid <= 160; grid += 20) {
            ctx.beginPath()
            ctx.moveTo(-160, grid)
            ctx.lineTo(160, grid)
            ctx.moveTo(grid, -160)
            ctx.lineTo(grid, 160)
            ctx.stroke()
        }

        const glow = ctx.createRadialGradient(0, 0, 24, 0, 0, 150)
        glow.addColorStop(0, "#6b6b43")
        glow.addColorStop(1, "#26382d")
        ctx.fillStyle = glow
        ctx.strokeStyle = "#a08c62"
        ctx.beginPath()
        ctx.arc(0, 0, 144, 0, Math.PI * 2)
        ctx.fill()
        ctx.stroke()

        ctx.strokeStyle = "#867c57"
        for (let ring = 56; ring <= 126; ring += 14) {
            ctx.beginPath()
            ctx.ellipse(-ring * 0.56, -ring, ring * 1.12, ring * 2)
            ctx.stroke()
            ctx.beginPath()
            ctx.ellipse(-ring, -ring * 0.56, ring * 2, ring * 1.12)
            ctx.stroke()
        }

        ctx.strokeStyle = "#e7c788"
        ctx.lineWidth = 2
        ctx.fillStyle = "#24332a"
        ctx.beginPath()
        ctx.moveTo(-66, -37)
        ctx.quadraticCurveTo(-34, -50, 0, -27)
        ctx.quadraticCurveTo(34, -50, 66, -37)
        ctx.lineTo(66, 39)
        ctx.quadraticCurveTo(32, 29, 0, 50)
        ctx.quadraticCurveTo(-32, 29, -66, 39)
        ctx.closePath()
        ctx.fill()
        ctx.stroke()
        ctx.beginPath()
        ctx.moveTo(0, -27)
        ctx.lineTo(0, 50)
        for (let line = -18; line <= 22; line += 13) {
            ctx.moveTo(-51, line - 2)
            ctx.quadraticCurveTo(-33, line - 6, -13, line + 5)
            ctx.moveTo(13, line + 5)
            ctx.quadraticCurveTo(33, line - 6, 51, line - 2)
        }
        ctx.stroke()

        ctx.fillStyle = "#e7c788"
        for (const point of [[-144, 0], [144, 0], [0, -144], [0, 144]]) {
            ctx.beginPath()
            ctx.arc(point[0], point[1], 3.5, 0, Math.PI * 2)
            ctx.fill()
        }
    }
}
