(function(window) {
    'use strict';
    
    var MV = window.MV || {};
    window.MV = MV;

    MV.Constants = {
    ModifyFlag: {
        MoveCenter: 0,
        MovePoint: 1,
        Scale: 2,
        Angle: 3
    },

    DrawState: {
        None: 0,
        Draw: 1,
        Modify: 2,
        Zoom: 3,
        Move: 4,
        Reset: 5,
        MoveROI: 6,
        StartMoveROI: 7,
        Measure: 8,
        AIDraw: 9,
        StartModifyROI: 10
    },

    ShapeDraw: {
        Point: 0,
        Line: 1,
        HLine: 2,
        VLine: 3,
        Rect1: 4,
        Rect2: 5,
        Circle: 6,
        Ellipse: 7,
        Arc: 8,
        Polygon: 9,
        Any: 10,
        PolygonEdge: 11,
        AnyEdge: 12,
        PointsEdge: 13,
        RegionEdge: 14,
        CircleRing: 15,
        EllipseRing: 16
    },

    ImageMode: {
        FitToWindow: 0,
        FitToWidth: 1,
        FitToHeight: 2,
        FitRatioAuto: 3
    },

    AlignMode: {
        CenterAlignMode: 0,
        TopLeftAlignMode: 1
    },

    BrowseMode: {
        NoneBrowse: 0,
        PrevBrowse: 1,
        NextBrowse: 2
    },

    ShapeDrawFlag: {
        NoneDrawFlag: 0x0,
        PointFlag: 0x1,
        LineFlag: 0x2,
        Rect1Flag: 0x4,
        Rect2Flag: 0x8,
        CircleFlag: 0x10,
        EllipseFlag: 0x20,
        PolygonFlag: 0x40,
        PolygonEdgeFlag: 0x80,
        AnyFlag: 0x100,
        AnyEdgeFlag: 0x200,
        CircleRingFlag: 0x400,
        EllipseRingFlag: 0x800,
        EraseFlag: 0x1000,
        AllDrawFlag: 0xffffffff,
        RectsFlag: 0x4 | 0x8,
        CirclesFlag: 0x10 | 0x20,
        RingsFlag: 0x400 | 0x800,
        PolygonsFlag: 0x40 | 0x80 | 0x100 | 0x200
    },

    DefaultValues: {
        DrawColor: { r: 0, g: 255, b: 0, a: 128 },
        DrawLineWidth: 2,
        DrawEdgeWidth: 20,
        EraseWidth: 20,
        DrawArrowSize: 10,
        ControlRectSize: 10,
        DistanceMove: 10,
        MeasureScale: 1.0
    },

    CV_PI: Math.PI,

    Utils: {
        isEmpty(value) {
            return value === null || value === undefined;
        },

        isValidNumber(value) {
            return typeof value === 'number' && !isNaN(value);
        },

        clamp(value, min, max) {
            return Math.min(Math.max(value, min), max);
        },

        distance(x1, y1, x2, y2) {
            const dx = x2 - x1;
            const dy = y2 - y1;
            return Math.sqrt(dx * dx + dy * dy);
        },

        degToRad(deg) {
            return deg * Math.PI / 180.0;
        },

        radToDeg(rad) {
            return rad * 180.0 / Math.PI;
        },

        pointInRect(px, py, rx, ry, rw, rh) {
            return px >= rx && px <= rx + rw && py >= ry && py <= ry + rh;
        },

        getRectByPoints(p1, p2) {
            const x = Math.min(p1.x, p2.x);
            const y = Math.min(p1.y, p2.y);
            const w = Math.abs(p2.x - p1.x);
            const h = Math.abs(p2.y - p1.y);
            return { 
                x, y, w, h,
                center: { x: x + w/2, y: y + h/2 },
                left: x,
                top: y,
                right: x + w,
                bottom: y + h,
				width: w,
				height: h
            };
        },

        getColorString(color) {
            if (typeof color === 'string') return color;
            const { r, g, b, a = 255 } = color;
            return `rgba(${r},${g},${b},${a / 255})`;
        },

        hexToRgb(hex) {
            const result = /^#?([a-f\d]{2})([a-f\d]{2})([a-f\d]{2})$/i.exec(hex);
            return result ? {
                r: parseInt(result[1], 16),
                g: parseInt(result[2], 16),
                b: parseInt(result[3], 16),
                a: 255
            } : null;
        },

        rgbToHex(r, g, b) {
            return "#" + ((1 << 24) + (r << 16) + (g << 8) + b).toString(16).slice(1);
        },

        createFontString(font) {
            const parts = [];
            if (font.style) parts.push(font.style);
            if (font.weight) parts.push(font.weight);
            if (font.size) parts.push(font.size + 'px');
            if (font.family) parts.push(font.family);
            return parts.join(' ');
        }
    }
};

window.MV = MV;
})(window);
