// Geometry depends only on committed/preview configuration and viewport, never
// on telemetry or text metrics. The caller retains the original instance sizes.
function arrange(entries, availableWidth, compactLane, maximumHeight, factor) {
    const width = Math.max(0, Number(availableWidth) || 0)
    const scale = Math.max(0.5, Number(factor) || 1)
    const gap = 8
    function pack(limit) {
        let items = [], overflow = [], x = 0, y = 0, rowHeight = 0, used = 0
        for (let row of entries || []) {
            const compact = row.format === "compact"
            const minWidth = (compact ? Number(row.minWidth) || 38 : 160) * scale
            const desiredWidth = Math.max(minWidth, Number(row.width || (compact ? 96 : 320)) * scale)
            const height = Math.max((compact ? 32 : 100) * scale, Number(row.height || (compact ? 40 : 240)) * scale)
            if (limit < minWidth || (compactLane && (!compact || height > 80 * scale))) {
                overflow.push(row)
                continue
            }
            const itemWidth = Math.min(desiredWidth, limit)
            if (x > 0 && x + itemWidth > limit) {
                if (compactLane) {overflow.push(row); continue}
                y += rowHeight + gap
                x = 0; rowHeight = 0
            }
            if (maximumHeight > 0 && y + height > maximumHeight) {overflow.push(row); continue}
            items.push({instanceId: row.instanceId, x: x, y: y, width: itemWidth, height: height})
            used = Math.max(used, x + itemWidth)
            x += itemWidth + gap
            rowHeight = Math.max(rowHeight, height)
        }
        return {items: items, overflow: overflow, width: used, height: items.length ? y + rowHeight : 0}
    }
    let result = pack(width)
    if (compactLane && result.overflow.length) result = pack(Math.max(0, width - 38))
    result.moreX = compactLane ? Math.max(0, width - 32) : 0
    if (result.overflow.length) result.height = Math.max(result.height, 32 * scale)
    return result
}
function desiredLaneWidth(entries, factor) {
    const scale = Number(factor) || 1
    let width = 0
    for (let row of entries || []) width += Math.max(38, Number(row.width) || 96) * scale + 8
    return Math.max(0, width - 8)
}
