(function(window) {
    'use strict';
    
    var MV = window.MV || {};
    window.MV = MV;

    class ModifyPoint {
    constructor(flag = MV.Constants.ModifyFlag.MoveCenter, point = { x: 0, y: 0 }, idx = -1) {
        this._flag = flag;
        this._point = { ...point };
        this._idx = idx;
    }

    static fromQPointF(flag, point, idx = -1) {
        return new ModifyPoint(flag, { x: point.x, y: point.y }, idx);
    }

    get flag() { return this._flag; }
    get point() { return this._point; }
    get idx() { return this._idx; }
    set flag(v) { this._flag = v; }
    set point(v) { this._point = { ...v }; }
    set idx(v) { this._idx = v; }
}

class RotateROIExtend {
    constructor(startAngle = 0, endAngle = 360, delta = 0) {
        this._startAngle = startAngle;
        this._endAngle = endAngle;
        this._delta = delta;
    }

    clone() {
        return new RotateROIExtend(this._startAngle, this._endAngle, this._delta);
    }

    get startAngle() { return this._startAngle; }
    get endAngle() { return this._endAngle; }
    get delta() { return this._delta; }
    set startAngle(v) { this._startAngle = v; }
    set endAngle(v) { this._endAngle = v; }
    set delta(v) { this._delta = v; }
}

class RotateROI {
    constructor(center = { x: 0, y: 0 }, size = { width: 0, height: 0 }, angle = 0) {
        this._center = { ...center };
        this._size = { ...size };
        this._angle = angle;
    }

    clone() {
        return new RotateROI({ ...this._center }, { ...this._size }, this._angle);
    }

    get center() { return this._center; }
    get size() { return this._size; }
    get angle() { return this._angle; }
    set center(v) { this._center = { ...v }; }
    set size(v) { this._size = { ...v }; }
    set angle(v) { this._angle = v; }

    boundRect() {
        const w = this._size.width;
        const h = this._size.height;
        const cx = this._center.x;
        const cy = this._center.y;
        const angleRad = this._angle * Math.PI / 180;
        const cos = Math.abs(Math.cos(angleRad));
        const sin = Math.abs(Math.sin(angleRad));
        const bw = w * cos + h * sin;
        const bh = w * sin + h * cos;
        return {
            x: cx - bw / 2,
            y: cy - bh / 2,
            width: bw,
            height: bh,
            center: { x: cx, y: cy },
            left: cx - bw / 2,
            top: cy - bh / 2,
            right: cx + bw / 2,
            bottom: cy + bh / 2
        };
    }

    boundRectF() {
        return this.boundRect();
    }
}

class DrawString {
    constructor(p = { x: 0, y: 0 }, color = { r: 0, g: 255, b: 0, a: 255 }, font = { family: 'Arial', size: 12 }, str = '', windowFontSize = true, global = false) {
        this._p = { ...p };
        this._color = { ...color };
        this._font = { ...font };
        this._str = str;
        this._visible = true;
        this._windowFontSize = windowFontSize;
        this._global = global;
    }

    clone() {
        const ds = new DrawString({ ...this._p }, { ...this._color }, { ...this._font }, this._str, this._windowFontSize, this._global);
        ds._visible = this._visible;
        return ds;
    }

    get p() { return this._p; }
    get color() { return this._color; }
    get font() { return this._font; }
    get str() { return this._str; }
    get visible() { return this._visible; }
    get windowFontSize() { return this._windowFontSize; }
    get global() { return this._global; }
    set p(v) { this._p = { ...v }; }
    set color(v) { this._color = { ...v }; }
    set font(v) { this._font = { ...v }; }
    set str(v) { this._str = v; }
    set visible(v) { this._visible = v; }
}

class DrawROI {
    static GlobalState = {
        Local: 0,
        Global: 1,
        ProGlobal: 2
    };

    constructor(points = [], shape = MV.Constants.ShapeDraw.Rect2) {
        this._points = Array.isArray(points) ? points.map(p => ({ ...p })) : [];
        this._pointsSelected = [];
        this._modifyPoints = [];
        this._rr = new RotateROI();
        this._re = new RotateROIExtend();
        this._shape = shape;
        this._visible = true;
        this._select = false;
        this._color = { r: 0, g: 255, b: 0, a: 128 };
        this._arrowSize = 10;
        this._eraseWidth = 20;
        this._index = -1;
        this._modifyIndex = -1;
        this._holes = [];
        this._label = '';
        this._labelIndex = 0;
        this._edgeLineWidth = 10;
        this._score = 0;
        this._calcArea = 0;
        this._global = DrawROI.GlobalState.Local;
    }

    static createWithPoints(points, shape) {
        return new DrawROI(points, shape);
    }

    static createWithHoles(points, holes, shape) {
        const roi = new DrawROI(points, shape);
        roi._holes = holes.map(h => h.map(p => ({ ...p })));
        return roi;
    }

    static createWithRotateRect(rr, shape) {
        const roi = new DrawROI([], shape);
        roi._rr = rr instanceof RotateROI ? rr.clone() : new RotateROI(rr.center, rr.size, rr.angle);
        return roi;
    }

    static createWithRotateRectAndExtend(rr, re, shape) {
        const roi = DrawROI.createWithRotateRect(rr, shape);
        roi._re = re instanceof RotateROIExtend ? re.clone() : new RotateROIExtend(re.startAngle, re.endAngle, re.delta);
        return roi;
    }

    clone() {
        const roi = new DrawROI(
            this._points.map(p => ({ ...p })),
            this._shape
        );
        roi._pointsSelected = [...this._pointsSelected];
        roi._modifyPoints = this._modifyPoints.map(p => new ModifyPoint(p.flag, { ...p.point }, p.idx));
        roi._rr = this._rr.clone();
        roi._re = this._re.clone();
        roi._shape = this._shape;
        roi._visible = this._visible;
        roi._select = this._select;
        roi._color = { ...this._color };
        roi._arrowSize = this._arrowSize;
        roi._eraseWidth = this._eraseWidth;
        roi._index = this._index;
        roi._modifyIndex = this._modifyIndex;
        roi._holes = this._holes.map(h => h.map(p => ({ ...p })));
        roi._label = this._label;
        roi._labelIndex = this._labelIndex;
        roi._edgeLineWidth = this._edgeLineWidth;
        roi._score = this._score;
        roi._calcArea = this._calcArea;
        roi._global = this._global;
        return roi;
    }

    get points() { return this._points; }
    get pointsSelected() { return this._pointsSelected; }
    get modifyPoints() { return this._modifyPoints; }
    get rr() { return this._rr; }
    get re() { return this._re; }
    get shape() { return this._shape; }
    get visible() { return this._visible; }
    get select() { return this._select; }
    get color() { return this._color; }
    get arrowSize() { return this._arrowSize; }
    get eraseWidth() { return this._eraseWidth; }
    get index() { return this._index; }
    get modifyIndex() { return this._modifyIndex; }
    get holes() { return this._holes; }
    get label() { return this._label; }
    get labelIndex() { return this._labelIndex; }
    get edgeLineWidth() { return this._edgeLineWidth; }
    get score() { return this._score; }
    get calcArea() { return this._calcArea; }
    get global() { return this._global; }

    set points(v) { this._points = Array.isArray(v) ? v.map(p => ({ ...p })) : []; }
    set pointsSelected(v) { this._pointsSelected = [...v]; }
    set modifyPoints(v) { this._modifyPoints = v; }
    set rr(v) { this._rr = v; }
    set re(v) { this._re = v; }
    set shape(v) { this._shape = v; }
    set visible(v) { this._visible = v; }
    set select(v) { this._select = v; }
    set color(v) { this._color = { ...v }; }
    set arrowSize(v) { this._arrowSize = v; }
    set eraseWidth(v) { this._eraseWidth = v; }
    set index(v) { this._index = v; }
    set modifyIndex(v) { this._modifyIndex = v; }
    set holes(v) { this._holes = Array.isArray(v) ? v.map(h => Array.isArray(h) ? h.map(p => ({ ...p })) : []) : []; }
    set label(v) { this._label = v; }
    set labelIndex(v) { this._labelIndex = v; }
    set edgeLineWidth(v) { this._edgeLineWidth = v; }
    set score(v) { this._score = v; }
    set calcArea(v) { this._calcArea = v; }
    set global(v) { this._global = v; }

    // 孔洞管理方法 - 确保内存隔离
    addHole(hole) {
        if (Array.isArray(hole)) {
            this._holes.push(hole.map(p => ({ ...p })));
        }
    }

    getHole(index) {
        if (index >= 0 && index < this._holes.length) {
            return this._holes[index].map(p => ({ ...p }));
        }
        return [];
    }

    getHoleCount() {
        return this._holes.length;
    }

    clearHoles() {
        this._holes = [];
    }

    removeHole(index) {
        if (index >= 0 && index < this._holes.length) {
            this._holes.splice(index, 1);
        }
    }

    // 获取孔洞的只读引用（用于渲染，不修改）
    getHolesRef() {
        return this._holes;
    }

    isArc() {
        return this._shape === MV.Constants.ShapeDraw.Arc;
    }

    isAllArc() {
        return this._shape === MV.Constants.ShapeDraw.Arc ||
               this._shape === MV.Constants.ShapeDraw.CircleRing ||
               this._shape === MV.Constants.ShapeDraw.EllipseRing;
    }

    isRotate() {
        return this._shape === MV.Constants.ShapeDraw.Rect2 ||
               this._shape === MV.Constants.ShapeDraw.Circle ||
               this._shape === MV.Constants.ShapeDraw.Ellipse ||
               this._shape === MV.Constants.ShapeDraw.Arc ||
               this._shape === MV.Constants.ShapeDraw.CircleRing ||
               this._shape === MV.Constants.ShapeDraw.EllipseRing;
    }

    isTwoPoint() {
        return this._shape === MV.Constants.ShapeDraw.Rect1 ||
               this._shape === MV.Constants.ShapeDraw.Line;
    }

    isOnePoint() {
        return this._shape === MV.Constants.ShapeDraw.Point ||
               this._shape === MV.Constants.ShapeDraw.HLine ||
               this._shape === MV.Constants.ShapeDraw.VLine;
    }

    isMorePoint() {
        return this._shape === MV.Constants.ShapeDraw.Polygon ||
               this._shape === MV.Constants.ShapeDraw.Any ||
               this._shape === MV.Constants.ShapeDraw.PolygonEdge ||
               this._shape === MV.Constants.ShapeDraw.AnyEdge;
    }

    isEdge() {
        return this._shape === MV.Constants.ShapeDraw.AnyEdge ||
               this._shape === MV.Constants.ShapeDraw.PolygonEdge ||
               this._shape === MV.Constants.ShapeDraw.Line ||
               this._shape === MV.Constants.ShapeDraw.PointsEdge ||
               this._shape === MV.Constants.ShapeDraw.RegionEdge;
    }

    isPolyLine() {
        return this._shape === MV.Constants.ShapeDraw.AnyEdge ||
               this._shape === MV.Constants.ShapeDraw.PolygonEdge ||
               this._shape === MV.Constants.ShapeDraw.Line;
    }

    isLine() {
        return this._shape === MV.Constants.ShapeDraw.Line ||
               this._shape === MV.Constants.ShapeDraw.HLine ||
               this._shape === MV.Constants.ShapeDraw.VLine ||
               this._shape === MV.Constants.ShapeDraw.AnyEdge ||
               this._shape === MV.Constants.ShapeDraw.PolygonEdge ||
               this._shape === MV.Constants.ShapeDraw.PointsEdge;
    }

    isRing() {
        return this._shape === MV.Constants.ShapeDraw.CircleRing ||
               this._shape === MV.Constants.ShapeDraw.EllipseRing;
    }

    isPolygon() {
        return this._shape === MV.Constants.ShapeDraw.Polygon ||
               this._shape === MV.Constants.ShapeDraw.Any ||
               this._shape === MV.Constants.ShapeDraw.RegionEdge;
    }

    empty() {
        if (this.isRotate()) {
            return this._rr.size.width <= 0 || this._rr.size.height <= 0;
        }
        return this._points.length < 1;
    }

    getPoint(index) {
        if (index >= 0 && index < this._points.length) {
            return { x: this._points[index].x, y: this._points[index].y };
        }
        return { x: 0, y: 0 };
    }

    getPointCount() {
        return this._points.length;
    }

    getPointsAsArray() {
        return this._points.map(p => ({ x: p.x, y: p.y }));
    }

    getBoundingRect() {
        if (this._points.length === 0) {
            if (this.isRotate()) {
                return this._rr.boundRect();
            }
            return { x: 0, y: 0, width: 0, height: 0 };
        }
        let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
        for (const p of this._points) {
            minX = Math.min(minX, p.x);
            minY = Math.min(minY, p.y);
            maxX = Math.max(maxX, p.x);
            maxY = Math.max(maxY, p.y);
        }
        return { x: minX, y: minY, width: maxX - minX, height: maxY - minY };
    }

    getCenter() {
        if (this.isRotate()) {
            return { ...this._rr.center };
        }
        const rect = this.getBoundingRect();
        return { x: rect.x + rect.width / 2, y: rect.y + rect.height / 2 };
    }

    offset(ox, oy) {
        for (const p of this._points) {
            p.x += ox;
            p.y += oy;
        }
        if (this.isRotate()) {
            this._rr.center.x += ox;
            this._rr.center.y += oy;
        }
        for (const hole of this._holes) {
            for (const p of hole) {
                p.x += ox;
                p.y += oy;
            }
        }
    }

    scale(sx, sy) {
        const center = this.getCenter();
        for (const p of this._points) {
            p.x = (p.x - center.x) * sx + center.x;
            p.y = (p.y - center.y) * sy + center.y;
        }
        if (this.isRotate()) {
            this._rr.size.width *= sx;
            this._rr.size.height *= sy;
        }
    }

    genRotate(cast = false) {
        if (this.isTwoPoint() && this._points.length >= 2) {
            const p1 = this._points[0];
            const p2 = this._points[1];
            const cx = (p1.x + p2.x) / 2;
            const cy = (p1.y + p2.y) / 2;
            const w = Math.sqrt(Math.pow(p2.x - p1.x, 2) + Math.pow(p2.y - p1.y, 2));
            const angle = Math.atan2(p2.y - p1.y, p2.x - p1.x) * 180 / Math.PI;
            this._rr.center = { x: cx, y: cy };
            this._rr.size = { width: w, height: 0 };
            this._rr.angle = angle;
        } else if (this.isMorePoint() && this._points.length > 0) {
            const rect = this.getBoundingRect();
            this._rr.center = { x: rect.x + rect.width / 2, y: rect.y + rect.height / 2 };
            this._rr.size = { width: rect.width, height: rect.height };
        }
    }

    toJSON() {
        return {
            points: this._points,
            shape: this._shape,
            rr: { center: this._rr.center, size: this._rr.size, angle: this._rr.angle },
            re: { startAngle: this._re.startAngle, endAngle: this._re.endAngle, delta: this._re.delta },
            color: this._color,
            visible: this._visible,
            select: this._select,
            arrowSize: this._arrowSize,
            eraseWidth: this._eraseWidth,
            holes: this._holes,
            label: this._label,
            edgeLineWidth: this._edgeLineWidth,
            score: this._score,
            global: this._global
        };
    }

    fromJSON(json) {
        if (json.points) this._points = json.points;
        if (json.shape !== undefined) this._shape = json.shape;
        if (json.rr) {
            this._rr = new RotateROI(json.rr.center, json.rr.size, json.rr.angle);
        }
        if (json.re) {
            this._re = new RotateROIExtend(json.re.startAngle, json.re.endAngle, json.re.delta);
        }
        if (json.color) this._color = json.color;
        if (json.visible !== undefined) this._visible = json.visible;
        if (json.select !== undefined) this._select = json.select;
        if (json.arrowSize !== undefined) this._arrowSize = json.arrowSize;
        if (json.eraseWidth !== undefined) this._eraseWidth = json.eraseWidth;
        if (json.holes) this._holes = json.holes.map(h => h.map(p => ({ ...p })));
        if (json.label) this._label = json.label;
        if (json.edgeLineWidth !== undefined) this._edgeLineWidth = json.edgeLineWidth;
        if (json.score !== undefined) this._score = json.score;
        if (json.global !== undefined) this._global = json.global;
    }

    isValid() {
        if (this.isRotate()) {
            return this._rr.size.width > 0 && this._rr.size.height > 0;
        }
        return this._points.length > 0;
    }
}

MV.ROIData = {
    ModifyPoint,
    RotateROIExtend,
    RotateROI,
    DrawString,
    DrawROI
};

window.MV = MV;
})(window);
