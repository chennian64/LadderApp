(function(window) {
    'use strict';
    
    var MV = window.MV || {};
    window.MV = MV;

    MV.CameraForm = class CameraForm {
    constructor(canvasElement, options = {}) {
        this._canvas = canvasElement;
        this._renderer = null;
        this._image = null;
        this._imageElement = null;
        this._pixelCanvas = null;
        this._pixelCtx = null;
        
        this._mouseDownPos = { x: 0, y: 0 };
        this._mouseUpPos = { x: 0, y: 0 };
        this._mouseMovePos = { x: 0, y: 0 };
        this._lastMousePos = { x: 0, y: 0 };
        
        this._drawROI = new MV.ROIData.DrawROI([], MV.Constants.ShapeDraw.Rect2);
        
        this._rois = [];
        this._objects = [];
        this._displayObjects = [];
        this._strings = [];
        this._displayStrings = [];
        this._selectROIs = [];
        
        this._drawTempRect = { x: 0, y: 0, width: 0, height: 0 };
        this._drawLine = null;
        
        this._drawShape = MV.Constants.ShapeDraw.Rect2;
        this._drawCross = false;
        this._drawFlag = MV.Constants.ShapeDrawFlag.AllDrawFlag;
        this._drawState = MV.Constants.DrawState.StartModifyROI;
        this._drawColor = { ...MV.Constants.DefaultValues.DrawColor };
        this._drawLabel = '';
        this._drawLineWidth = MV.Constants.DefaultValues.DrawLineWidth;
        this._drawEdgeWidth = MV.Constants.DefaultValues.DrawEdgeWidth;
        this._eraseWidth = MV.Constants.DefaultValues.EraseWidth;
        this._drawArrowSize = MV.Constants.DefaultValues.DrawArrowSize;
        
        this._imagePart = { x: 0, y: 0, width: 0, height: 0 };
        this._windowPart = { x: 0, y: 0, width: 0, height: 0 };
        this._window = { x: 0, y: 0, width: 0, height: 0 };
        
        this._drawROIIndexSize = 14;
        this._displayObject = true;
        this._displayROI = true;
        this._isFill = true;
        this._ctrlRectSize = MV.Constants.DefaultValues.ControlRectSize;
        this._lastModifyROI = null;
        
        this._onlyDisplay = false;
        this._showMenu = true;
        this._curSelectMainROI = null;
        this._distanceMove = MV.Constants.DefaultValues.DistanceMove;
        this._imageMode = MV.Constants.ImageMode.FitRatioAuto;
        this._alignMode = MV.Constants.AlignMode.CenterAlignMode;
        
        this._isFullScreen = false;
        this._canFullScreen = true;
        this._measureScale = MV.Constants.DefaultValues.MeasureScale;
        
        this._mouseLeftDown = false;
        this._mouseMiddleDown = false;
        this._mouseDoublePressed = false;
        this._isResetImage = true;
        this._isEraseMode = false;
        this._isAltDown = false;
        
        this._prevArrow = false;
        this._nextArrow = false;
        this._displayArrow = true;
        this._displayGrid = true;
        this._blendMode = false;
        this._lastImageURL = null;
        
        this._drawFont = { family: 'Arial', size: 14 };
        
        this._callbacks = {
            changedROI: [],
            drawROIEnd: [],
            getTempRect: [],
            selectROIIndexChanged: [],
            getDisplayInfo: [],
            doneEvent: [],
            regEvent: [],
            fullScreenEvent: [],
            changeOnlyDisplay: [],
            imagePartChanged: [],
            browse: [],
            changeImage: []
        };

        this._init(options);
    }

    _init(options) {
        if (!this._canvas) return;
        
        this._renderer = MV.CanvasRenderer.create(this._canvas).init();

        this._setupEventListeners();
        this._resize();
        
        this._canvas.style.cursor = 'pointer';
    }

    _setupEventListeners() {
        this._canvas.addEventListener('mousedown', (e) => this._onMouseDown(e));
        this._canvas.addEventListener('mousemove', (e) => this._onMouseMove(e));
        this._canvas.addEventListener('mouseup', (e) => this._onMouseUp(e));
        this._canvas.addEventListener('dblclick', (e) => this._onDoubleClick(e));
        this._canvas.addEventListener('wheel', (e) => this._onWheel(e));
        this._canvas.addEventListener('keydown', (e) => this._onKeyDown(e));
        this._canvas.addEventListener('keyup', (e) => this._onKeyUp(e));
        
        window.addEventListener('resize', () => this._resize());
        
        this._canvas.setAttribute('tabindex', '0');
        this._canvas.style.outline = 'none';
    }

    _resize() {
        if (!this._canvas) return;
        const rect = this._canvas.getBoundingClientRect();
        this._canvas.width = rect.width;
        this._canvas.height = rect.height;
        
        this._window = {
            x: 0,
            y: 0,
            width: rect.width,
            height: rect.height
        };
        
        this.updateWindowSize();
        this.update();
    }

    /**
     * Public method to trigger canvas resize
     * Call this when the container size changes externally
     */
    resize() {
        this._resize();
    }

    static getRad(deg) {
        return deg * Math.PI / 180.0;
    }

    static getDeg(rad) {
        return rad * 180.0 / Math.PI;
    }

    static convertToEccentricAngle(a, b, phi) {
        const pi = Math.PI;
        const half_pi = pi / 2;
        const angle = MV.CameraForm.getRad(phi);
        let ret = Math.atan(a / b * Math.tan(angle));
        if (ret > angle) {
            ret -= Math.floor((ret - angle) / pi) * pi;
            if (ret - angle > half_pi)
                ret -= pi;
        } else {
            ret += Math.floor((angle - ret) / pi) * pi;
            if (angle - ret > half_pi)
                ret += pi;
        }
        return MV.CameraForm.getDeg(ret);
    }

    static distancePL(p, lineStart, lineEnd) {
        const a = lineStart.y - lineEnd.y;
        const b = lineEnd.x - lineStart.x;
        const c = lineStart.x * lineEnd.y - lineStart.y * lineEnd.x;
        const sqrtv = Math.sqrt(a * a + b * b);
        if (sqrtv === 0) return 0;
        return Math.abs(a * p.x + b * p.y + c) / sqrtv;
    }

    static distancePP(p1, p2) {
        const dx = p1.x - p2.x;
        const dy = p1.y - p2.y;
        return Math.sqrt(dx * dx + dy * dy);
    }

    static angleLine(lineStart, lineEnd) {
        let dx = lineEnd.x - lineStart.x;
        if (dx === 0.0) dx = 0.000001;
        const dy = lineEnd.y - lineStart.y;
        const a = Math.atan2(dy, dx);
        return MV.CameraForm.getDeg(a);
    }

    static getEllipsePoint(ecf, angle) {
        const rMax = { ...ecf, _angle: angle };
        const p = [{ x: 1.0, y: 0.0 }];
        MV.CameraForm.rotatePointEllipse(rMax, p);
        MV.CameraForm.rotatePoint(ecf, p);
        return p[0];
    }

    static rotatePoint(m, x) {
        const size = x.length;
        const xc = m._center.x;
        const yc = m._center.y;
        let angle = m._angle;
        angle = MV.CameraForm.getRad(angle);
        for (let i = 0; i < size; i++) {
            const xs = x[i].x - xc;
            const ys = x[i].y - yc;
            const dx = xs * Math.cos(angle) + ys * Math.sin(angle) + xc;
            const dy = -xs * Math.sin(angle) + ys * Math.cos(angle) + yc;
            x[i].x = dx;
            x[i].y = dy;
        }
    }

    static rotatePointEllipse(m, x) {
        const h2d = new MV.TransformHelper();
        h2d.translate(m._center.x, m._center.y);
        h2d.rotate(m._angle);
        h2d.scale(m._size.width / 2.0, m._size.height / 2.0);
        const newX = h2d.map(x);
        for (let i = 0; i < x.length; i++) {
            x[i].x = newX[i].x;
            x[i].y = newX[i].y;
        }
    }

    static rotatePointScale(m, x) {
        const h2d = new MV.TransformHelper();
        h2d.translate(m._center.x, m.center.y);
        h2d.scale(m._size.width / 2.0, m._size.height / 2.0);
        h2d.rotate(m._angle);
        const newX = h2d.map(x);
        for (let i = 0; i < x.length; i++) {
            x[i].x = newX[i].x;
            x[i].y = newX[i].y;
        }
    }

    static getLineEquation(p, angleDeg, isClockwise) {
        if (isClockwise) angleDeg = -angleDeg;
        const angle_rad = MV.CameraForm.getRad(angleDeg);
        let k = Math.tan(angle_rad);
        let A = k, B = -1, C = p.y - k * p.x;
        if (angleDeg === 90 || angleDeg === -90) {
            A = 1;
            B = 0;
            C = -p.x;
        }
        return { A, B, C };
    }

    static projectPL(p, lineStart, lineEnd) {
        if (lineStart.x === lineEnd.x && lineStart.y === lineEnd.y) return { ...lineStart };
        const v = { x: lineEnd.x - lineStart.x, y: lineEnd.y - lineStart.y };
        const w = { x: p.x - lineStart.x, y: p.y - lineStart.y };
        const c1 = v.x * w.x + v.y * w.y;
        const c2 = v.x * v.x + v.y * v.y;
        if (c2 === 0) return { ...lineStart };
        const t = c1 / c2;
        return { x: lineStart.x + t * v.x, y: lineStart.y + t * v.y };
    }

    static projectPLG(p, A, B, C) {
        const denom = A * A + B * B;
        if (denom === 0) return { ...p };
        const t = (A * p.x + B * p.y + C) / denom;
        return { x: p.x - A * t, y: p.y - B * t };
    }

    calcNewCenter(pos, angle, p1, p2, center) {
        const p0 = MV.CameraForm.projectPL(pos, p1, p2);
        const c = { x: (p0.x + pos.x) / 2, y: (p0.y + pos.y) / 2 };
        let A, B, C;
        if (isNaN(angle)) {
            angle = MV.CameraForm.angleLine(p1, p2);
        }
        const eq = MV.CameraForm.getLineEquation(c, angle, false);
        A = eq.A; B = eq.B; C = eq.C;
        return MV.CameraForm.projectPLG(center, A, B, C);
    }

    getImageToWindowTransform() {
        return this._renderer ? this._renderer.getImageToWindowTransform() : new MV.TransformHelper();
    }

    getWindowToImageTransform() {
        return this._renderer ? this._renderer.getWindowToImageTransform() : new MV.TransformHelper();
    }

    windowToImagePoint(point) {
        if (!point) return;
        const t = this.getWindowToImageTransform();
        const p = t.mapPoint(point);
        point.x = p.x;
        point.y = p.y;
    }

    imageToWindowPoint(point) {
        if (!point) return;
        const t = this.getImageToWindowTransform();
        const p = t.mapPoint(point);
        point.x = p.x;
        point.y = p.y;
    }

    windowToImagePolygon(polygon) {
        const t = this.getWindowToImageTransform();
        return t.map(polygon);
    }

    imageToWindowPolygon(polygon) {
        if (!polygon || !Array.isArray(polygon) || polygon.length === 0) {
            return [];
        }
        const t = this.getImageToWindowTransform();
        return t.map(polygon);
    }

    windowToImagePolygon(polygon) {
        if (!polygon || !Array.isArray(polygon) || polygon.length === 0) {
            return [];
        }
        const t = this.getWindowToImageTransform();
        return t.map(polygon);
    }

    windowToImageRect(rect) {
        const t = this.getWindowToImageTransform();
        return t.mapRect(rect);
    }

    imageToWindowRect(rect) {
        const t = this.getImageToWindowTransform();
        return t.mapRect(rect);
    }

    windowToImageSize(size) {
        const partSize = this._imagePart;
        const windowSize = this._windowPart;
        if (!partSize.width || !partSize.height || !windowSize.width || !windowSize.height) return;
        const scaleX = partSize.width / windowSize.width;
        const scaleY = partSize.height / windowSize.height;
        size.width *= scaleX;
        size.height *= scaleY;
    }

    imageToWindowSize(size) {
        const partSize = this._imagePart;
        const windowSize = this._windowPart;
        if (!partSize.width || !partSize.height || !windowSize.width || !windowSize.height) return;
        const scaleX = windowSize.width / partSize.width;
        const scaleY = windowSize.height / partSize.height;
        size.width *= scaleX;
        size.height *= scaleY;
    }

    imageToWindowDouble(value) {
        const size = { width: value, height: value };
        this.imageToWindowSize(size);
        return size.width;
    }

    windowToImageDouble(value) {
        const size = { width: value, height: value };
        this.windowToImageSize(size);
        return size.width;
    }

    windowToImage(roi) {
        if (!roi) return roi;
        
        const output = roi.clone();
        let rrCenter = { ...roi.rr.center };
        let rrSize = { ...roi.rr.size };
        const arrowSize = { width: this._drawArrowSize, height: this._drawArrowSize };
        const delta = { width: roi.re.delta, height: roi.re.delta };
        const eraseSize = { width: roi.eraseWidth, height: roi.eraseWidth };
        const edgeLineWidth = { width: roi.edgeLineWidth, height: roi.edgeLineWidth };
        
        this.windowToImageSize(arrowSize);
        this.windowToImageSize(delta);
        this.windowToImagePoint(rrCenter);
        this.windowToImageSize(rrSize);
        this.windowToImageSize(eraseSize);
        this.windowToImageSize(edgeLineWidth);
        
        output.rr.center = rrCenter;
        output.rr.size = rrSize;
        output.arrowSize = arrowSize.width;
        output.re.delta = delta.width;
        output.eraseWidth = eraseSize.width;
        output.edgeLineWidth = edgeLineWidth.width;
        
        output.points = this.windowToImagePolygon(roi.points);
        output.holes = roi.holes && roi.holes.length > 0 ? roi.holes.map(h => this.windowToImagePolygon(h)) : [];
        output.modifyPoints = roi.modifyPoints && roi.modifyPoints.length > 0 ? roi.modifyPoints.map(p => {
            const pt = { ...p.point };
            this.windowToImagePoint(pt);
            return new MV.ROIData.ModifyPoint(p.flag, pt, p.idx);
        }) : [];
        
        return output;
    }

    imageToWindow(roi) {
        if (!roi) return roi;
        
        const output = roi.clone();
        let rrCenter = { ...roi.rr.center };
        let rrSize = { ...roi.rr.size };
        const arrowSize = { width: this._drawArrowSize, height: this._drawArrowSize };
        const delta = { width: roi.re.delta, height: roi.re.delta };
        const eraseSize = { width: roi.eraseWidth, height: roi.eraseWidth };
        const edgeLineWidth = { width: roi.edgeLineWidth, height: roi.edgeLineWidth };
        
        this.imageToWindowSize(arrowSize);
        this.imageToWindowSize(delta);
        this.imageToWindowPoint(rrCenter);
        this.imageToWindowSize(rrSize);
        this.imageToWindowSize(eraseSize);
        this.imageToWindowSize(edgeLineWidth);
        
        output.rr.center = rrCenter;
        output.rr.size = rrSize;
        output.arrowSize = arrowSize.width;
        output.re.delta = delta.width;
        output.eraseWidth = eraseSize.width;
        output.edgeLineWidth = edgeLineWidth.width;
        
        output.points = this.imageToWindowPolygon(roi.points);
        output.holes = roi.holes && roi.holes.length > 0 ? roi.holes.map(h => this.imageToWindowPolygon(h)) : [];
        output.modifyPoints = roi.modifyPoints && roi.modifyPoints.length > 0 ? roi.modifyPoints.map(p => {
            const pt = { ...p.point };
            this.imageToWindowPoint(pt);
            return new MV.ROIData.ModifyPoint(p.flag, pt, p.idx);
        }) : [];
        
        return output;
    }

    updateWindowSize() {
        if (!this._renderer) return;
        
        const windowScale = this._window.width > 0 && this._window.height > 0 ? this._window.width / this._window.height : 1;
        
        this._windowPart = { ...this._window };
        
        if (this._isResetImage || !this._imagePart.width) {
            if (this._image && this._image.width > 0 && this._image.height > 0) {
                this._imagePart = { x: 0, y: 0, width: this._image.width, height: this._image.height };
                const originalImagePart = { ...this._imagePart };
                let wc = 0, hc = 0;
                if (this._imageMode === MV.Constants.ImageMode.FitRatioAuto) {
                    const scale = originalImagePart.width / originalImagePart.height;
                    const wl = windowScale > scale;
                    if (wl) {
                        this._imagePart.width = this._imagePart.height * windowScale;
                    } else {
                        this._imagePart.height = this._imagePart.width / windowScale;
                    }
                    if (this._alignMode === MV.Constants.AlignMode.CenterAlignMode) {
                        hc = (this._imagePart.height - originalImagePart.height) / 2;
                        wc = (this._imagePart.width - originalImagePart.width) / 2;
                    }
                    this._imagePart.x -= wc;
                    this._imagePart.y -= hc;
                }
                this._emitImagePartChanged();
            } else {
                // Reset to default when no image
                this._imagePart = { x: 0, y: 0, width: 1, height: 1 };
            }
            this._isResetImage = false;
        }
        
        if (!this._image || !this._image.width || !this._image.height) {
            return;
        }
        
        const imagePart = this._imagePart;
        
        const fitWidth = this._imageMode === MV.Constants.ImageMode.FitToWidth;
        const fitHeight = this._imageMode === MV.Constants.ImageMode.FitToHeight;
        
        if (this._imageMode === MV.Constants.ImageMode.FitRatioAuto) {
            const scale = imagePart.width / imagePart.height;
            const windowScale2 = this._windowPart.width / this._windowPart.height;
            if (windowScale2 < scale) {
                this._windowPart.width = this._windowPart.height * scale;
            } else {
                this._windowPart.height = this._windowPart.width / scale;
            }
        } else if (fitWidth) {
            const scale = imagePart.width / imagePart.height;
            this._windowPart.height = this._windowPart.width / scale;
        } else if (fitHeight) {
            const scale = imagePart.width / imagePart.height;
            this._windowPart.width = this._windowPart.height * scale;
        }
        
        if (this._alignMode === MV.Constants.AlignMode.CenterAlignMode) {
            const cp = {
                x: this._windowPart.x + this._windowPart.width / 2,
                y: this._windowPart.y + this._windowPart.height / 2
            };
            const cw = { x: this._window.x + this._window.width / 2, y: this._window.y + this._window.height / 2 };
            const delta = { x: cw.x - cp.x, y: cw.y - cp.y };
            this._windowPart.x += delta.x;
            this._windowPart.y += delta.y;
        }
        
        if (this._renderer) {
            this._renderer.setWindowPart(this._windowPart);
            this._renderer.setImagePart(this._imagePart);
        }
    }

    update(redraw = true) {
        if (!this._renderer) return;
        
        this.updateWindowSize();
        
        this._renderer.setDrawColor(this._drawColor);
        this._renderer.setDrawLineWidth(this._drawLineWidth);
        this._renderer.setDrawFont(this._drawFont);
        this._renderer.setDisplayGrid(this._displayGrid);
        
        this._renderer.draw();
        
        if (!this._onlyDisplay || this._drawState === MV.Constants.DrawState.Zoom) {
            this.drawTempRect();
        }
        
        this.drawMeasureLine();
        this.drawPrevAndNext();
        
        if (this._drawCross) {
            this.drawTempCross();
        }
        
        if (this._displayROI && this._image && this._image.width > 0) {
            this.drawROIs();
        }
        
        if (this._displayObject && this._image && this._image.width > 0) {
            this.drawObjects();
            this.drawStrings(false);
            this.drawStrings(true);
        }
    }

    drawTempRect() {
        if (!this._renderer) return;
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        ctx.save();
        
        const color = this._drawColor;
        ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
        ctx.lineWidth = this._drawLineWidth;
        ctx.setLineDash([]);
        
        if (this._drawTempRect.width > 0 || this._drawTempRect.height > 0) {
            ctx.strokeRect(
                this._drawTempRect.x,
                this._drawTempRect.y,
                this._drawTempRect.width,
                this._drawTempRect.height
            );
        }
        
        if (this._drawROI && !this._drawROI.empty() && this._image && this._image.width > 0) {
            this.drawSingleROI(this._drawROI, this._canvas.width, this._canvas.height, this._rois.length, true);
        }
        
        ctx.restore();
    }

    drawMeasureLine() {
        if (!this._renderer || this._drawState !== MV.Constants.DrawState.Measure || !this._drawLine) return;
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const color = this._drawColor;
        const p1 = { ...this._drawLine.p1 };
        const p2 = { ...this._drawLine.p2 };
		const p1w = { ...this._drawLine.p1 };
        const p2w = { ...this._drawLine.p2 };
        this.windowToImagePoint(p1);
        this.windowToImagePoint(p2);
        
        ctx.save();
        ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
        ctx.lineWidth = this._drawLineWidth;
        ctx.beginPath();
        ctx.moveTo(this._drawLine.p1.x, this._drawLine.p1.y);
        ctx.lineTo(this._drawLine.p2.x, this._drawLine.p2.y);
        ctx.stroke();
        
        const arrowSize = this._drawArrowSize;
        this._drawArrowOnCanvas(ctx, this._drawLine.p1, this._drawLine.p2, arrowSize);
        
        const line = { p1, p2 };
        const dx = line.p2.x - line.p1.x;
        const dy = line.p2.y - line.p1.y;
        const length = Math.sqrt(dx * dx + dy * dy) * this._measureScale;
        const xl = dx * this._measureScale;
        const yl = dy * this._measureScale;
        
        ctx.fillStyle = MV.Constants.Utils.getColorString(color);
        ctx.font = `${this._drawFont.size}px ${this._drawFont.family}`;
        ctx.fillText(`D:${length.toFixed(1)},DX:${xl.toFixed(1)},DY:${yl.toFixed(1)}`, p2w.x, p2w.y);
        
        ctx.restore();
    }

    drawPrevAndNext() {
        if (!this._displayArrow || (!this._prevArrow && !this._nextArrow)) return;
        
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        ctx.save();
        
        let c = { r: 200, g: 200, b: 200, a: 200 };
        if (this._displayGrid) {
            c = { r: 127, g: 127, b: 127, a: 200 };
        }
        
        ctx.strokeStyle = MV.Constants.Utils.getColorString(c);
        ctx.lineWidth = 5;
        ctx.lineCap = 'round';
        ctx.lineJoin = 'round';
        
        const w = this._window.width;
        const offset = w / 20;
        const center = { x: this._window.x + w / 2, y: this._window.y + this._window.height / 2 };
        
        if (this._prevArrow) {
            this._drawOnlyArrowOnCanvas(ctx, center, { x: offset, y: center.y }, offset / 2);
        }
        if (this._nextArrow) {
            this._drawOnlyArrowOnCanvas(ctx, center, { x: w - offset, y: center.y }, offset / 2);
        }
        
        ctx.restore();
    }

    drawTempCross() {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const crossPos = { ...this._mouseMovePos };
        
        if (this._drawState === MV.Constants.DrawState.Draw && this._drawROI && this._drawROI.points.length > 0 && !this._isEraseMode) {
            crossPos.x = this._mouseDownPos.x;
            crossPos.y = this._mouseDownPos.y;
        }
        
        ctx.save();
        
        const color = this._drawColor;
        ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
        ctx.lineWidth = this._drawLineWidth;
        ctx.setLineDash([5, 5]);
        
        ctx.beginPath();
        ctx.moveTo(0, crossPos.y);
        ctx.lineTo(this._window.width, crossPos.y);
        ctx.moveTo(crossPos.x, 0);
        ctx.lineTo(crossPos.x, this._window.height);
        ctx.stroke();
        
        ctx.restore();
    }

    drawROIs() {
        if (!this._renderer) return;
        const w = this._canvas.width;
        const h = this._canvas.height;
        
        for (let i = 0; i < this._rois.length; i++) {
            this.drawSingleROI(this._rois[i], w, h, i, false);
        }
    }

    drawSingleROI(roi, w, h, idx, isTemp) {
        if (!roi.visible || !this._renderer) return;
        
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        this.getROIModifyPoints(roi);
		
        const it = this.imageToWindow(roi);
        
        // 对于使用 rr（旋转矩形）的形状，检查 rr 是否有效；对于使用 points 的形状，检查 points 是否有效
        const shape = roi.shape;
        const usesRR = shape === MV.Constants.ShapeDraw.Circle || 
                        shape === MV.Constants.ShapeDraw.Ellipse ||
                        shape === MV.Constants.ShapeDraw.Rect2 ||
                        shape === MV.Constants.ShapeDraw.Arc ||
                        shape === MV.Constants.ShapeDraw.CircleRing ||
                        shape === MV.Constants.ShapeDraw.EllipseRing;
        
        if (usesRR) {
            if (!it || !it.rr || !it.rr.center || !it.rr.size) return;
        } else {
            if (!it || !it.points || it.points.length === 0) return;
        }
        
        let dw = this._drawLineWidth;
        if (it.isLine()) {
            dw = it.edgeLineWidth;
        }
        
        ctx.save();
        
        if (roi.select) {
            this.genROIModifyControl(it, false);
        }
        
        const color = it.color;
        let tw = 0, th = 0;
        
        switch (it.shape) {
            case MV.Constants.ShapeDraw.Point:
                if (it.points.length > 0) {
                    this.drawCross(it.points[0], it.arrowSize / 2, 0, color, dw);
                    tw = it.points[0].x;
                    th = it.points[0].y + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.Circle:
                this.drawCircle(it);
                if (it.rr && it.rr.center && it.rr.size && it.rr.size.width) {
                    this.drawCross(it.rr.center, it.arrowSize, 0, color, dw);
                    tw = it.rr.center.x;
                    th = it.rr.boundRect().bottom + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.Ellipse:
                this.drawEllipse(it);
                if (it.rr && it.rr.center && it.rr.size && it.rr.size.width) {
                    const rect2 = it.rr.boundRect();
                    tw = rect2.center.x;
                    th = rect2.bottom + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.Line:
                if (it.points.length > 1) {
                    this.drawArrowOnCanvas(ctx, it.points[0], it.points[1], it.arrowSize, color, dw);
                    const rect3 = MV.Constants.Utils.getRectByPoints(it.points[0], it.points[1]);
                    tw = rect3.center.x;
                    th = rect3.bottom + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.HLine:
                if (it.points.length > 0) {
                    ctx.beginPath();
                    ctx.moveTo(0, it.points[0].y);
                    ctx.lineTo(w, it.points[0].y);
                    ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
                    ctx.lineWidth = dw;
                    ctx.stroke();
                    tw = it.points[0].x;
                    th = it.points[0].y + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.VLine:
                if (it.points.length > 0) {
                    ctx.beginPath();
                    ctx.moveTo(it.points[0].x, 0);
                    ctx.lineTo(it.points[0].x, h);
                    ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
                    ctx.lineWidth = dw;
                    ctx.stroke();
                    tw = it.points[0].x + this._drawROIIndexSize;
                    th = it.points[0].y;
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect1:
                if (it.points.length > 1) {
                    this.drawRect1(it);
                    const rect4 = MV.Constants.Utils.getRectByPoints(it.points[0], it.points[1]);
                    tw = rect4.center.x;
                    th = rect4.bottom + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.Any:
            case MV.Constants.ShapeDraw.Polygon:
                this.drawPolygon(it, true, 1);
                if (it.points.length > 0) {
                    const rect5 = this.getBoundingRect(it.points);
                    tw = rect5.center.x;
                    th = rect5.bottom + this._drawROIIndexSize;
                }
                this.drawRect2ImagePolygon(it);
                break;
                
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.PolygonEdge:
                this.drawPolygon(it, false, this.getDrawPolyLineWidth(roi, isTemp));
                if (it.points.length > 0) {
                    const rect6 = this.getBoundingRect(it.points);
                    tw = rect6.center.x;
                    th = rect6.bottom + this._drawROIIndexSize;
                }
                this.drawRect2ImagePolygon(it);
                break;
                
            case MV.Constants.ShapeDraw.Rect2:
                this.drawRect2Image(it);
                if (it.rr && it.rr.size && it.rr.size.width && it.rr.center) {
                    const rect7 = it.rr.boundRect();
                    tw = rect7.center.x;
                    th = rect7.bottom + this._drawROIIndexSize;
                }
                break;
                
            case MV.Constants.ShapeDraw.CircleRing:
            case MV.Constants.ShapeDraw.EllipseRing:
                this.drawRegionRing(roi);
                if (it.rr && it.rr.center && it.rr.size && it.rr.size.width) {
                    const brf = it.rr.boundRect();
                    tw = it.rr.center.x;
                    th = brf.bottom + this._drawROIIndexSize;
                }
                break;
        }
        
        ctx.fillStyle = MV.Constants.Utils.getColorString(color);
        ctx.font = `${this._drawFont.size}px ${this._drawFont.family}`;
        ctx.fillText(`${idx}:${it.label}`, tw, th);
        
        ctx.restore();
    }

    drawObjects() {
        if (!this._renderer) return;
        const w = this._canvas.width;
        const h = this._canvas.height;
        
        for (const obj of this._displayObjects) {
            this.drawSingleObject(obj, w, h);
        }
    }

    drawSingleObject(roi, w, h) {
        if (!roi.visible || !this._renderer) return;
        
        const it = this.imageToWindow(roi);
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        let dw = this._drawLineWidth;
        if (it.isLine()) {
            dw = it.edgeLineWidth;
        }
        
        ctx.save();
        
        const color = it.color;
        
        switch (it.shape) {
            case MV.Constants.ShapeDraw.Point:
                if (it.points.length > 0) {
                    this.drawCross(it.points[0], it.arrowSize / 2, 0, color, dw);
                }
                break;
                
            case MV.Constants.ShapeDraw.Circle:
                this.drawCircle(it);
                break;
                
            case MV.Constants.ShapeDraw.Ellipse:
                this.drawEllipse(it);
                break;
                
            case MV.Constants.ShapeDraw.Arc:
                if (it.rr.boundRect) {
                    const br = it.rr.boundRect();
                    ctx.beginPath();
                    ctx.arc(it.rr.center.x, it.rr.center.y, br.width / 2, 
                        MV.CameraForm.getRad(it.re.startAngle), 
                        MV.CameraForm.getRad(it.re.endAngle));
                    ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
                    ctx.lineWidth = dw;
                    ctx.stroke();
                }
                break;
                
            case MV.Constants.ShapeDraw.Line:
                if (it.points.length > 1) {
                    this.drawArrowOnCanvas(ctx, it.points[0], it.points[1], it.arrowSize, color, dw);
                }
                break;
                
            case MV.Constants.ShapeDraw.HLine:
                if (it.points.length > 0) {
                    ctx.beginPath();
                    ctx.moveTo(0, it.points[0].y);
                    ctx.lineTo(w, it.points[0].y);
                    ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
                    ctx.lineWidth = dw;
                    ctx.stroke();
                }
                break;
                
            case MV.Constants.ShapeDraw.VLine:
                if (it.points.length > 0) {
                    ctx.beginPath();
                    ctx.moveTo(it.points[0].x, 0);
                    ctx.lineTo(it.points[0].x, h);
                    ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
                    ctx.lineWidth = dw;
                    ctx.stroke();
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect1:
                this.drawRect1(it);
                break;
                
            case MV.Constants.ShapeDraw.Any:
            case MV.Constants.ShapeDraw.Polygon:
                this.drawPolygon(it, true, 1);
                break;
                
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.PolygonEdge:
                this.drawPolygon(it, false, this.getDrawPolyLineWidth(roi, false));
                break;
                
            case MV.Constants.ShapeDraw.Rect2:
                this.drawRect2Image(it);
                break;
                
            case MV.Constants.ShapeDraw.PointsEdge:
                if (it.points.length > 0) {
                    for (const p of it.points) {
                        this.drawCross(p, it.arrowSize / 2, 0, color, 2);
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.RegionEdge:
                this.drawRegion(it);
                break;
                
            case MV.Constants.ShapeDraw.CircleRing:
            case MV.Constants.ShapeDraw.EllipseRing:
                this.drawRegionRing(roi);
                break;
        }
        
        ctx.restore();
    }

    drawStrings(global) {
        if (!this._renderer) return;
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const strings = global ? this._displayStrings : this._strings;
        
        for (const str of strings) {
            if (!str.visible || str.global !== global) continue;
            
            let ps = { ...str.p };
            if (!global) {
                this.imageToWindowPoint(ps);
            }
            
            ctx.save();
            ctx.fillStyle = MV.Constants.Utils.getColorString(str.color);
            ctx.font = `${str.font.size}px ${str.font.family}`;
            ctx.fillText(str.str, ps.x, ps.y);
            ctx.restore();
        }
    }

    drawCross(point, size, angle, color, lineWidth) {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        ctx.save();
        const halfSize = size / 2;
        ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
        ctx.lineWidth = lineWidth;
        ctx.beginPath();
        ctx.moveTo(point.x - halfSize, point.y);
        ctx.lineTo(point.x + halfSize, point.y);
        ctx.moveTo(point.x, point.y - halfSize);
        ctx.lineTo(point.x, point.y + halfSize);
        ctx.stroke();
        ctx.restore();
    }

    drawArrowOnCanvas(ctx, sp, ep, size, color, lineWidth) {
        if (!ctx) return;
        
        ctx.save();
        ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
        ctx.lineWidth = lineWidth;
        ctx.beginPath();
        ctx.moveTo(sp.x, sp.y);
        ctx.lineTo(ep.x, ep.y);
        ctx.stroke();
        
        const angle = Math.atan2(ep.y - sp.y, ep.x - sp.x);
        const headAngle = Math.PI / 6;
        ctx.lineWidth = 1;
        ctx.beginPath();
        ctx.moveTo(ep.x, ep.y);
        ctx.lineTo(
            ep.x - size * Math.cos(angle - headAngle),
            ep.y - size * Math.sin(angle - headAngle)
        );
        ctx.moveTo(ep.x, ep.y);
        ctx.lineTo(
            ep.x - size * Math.cos(angle + headAngle),
            ep.y - size * Math.sin(angle + headAngle)
        );
        ctx.stroke();
        
        ctx.restore();
    }

    _drawArrowOnCanvas(ctx, sp, ep, size) {
        if (!ctx) return;
        
        ctx.save();
        const angle = Math.atan2(ep.y - sp.y, ep.x - sp.x);
        const headAngle = Math.PI / 6;
        
        ctx.beginPath();
        ctx.moveTo(ep.x, ep.y);
        ctx.lineTo(
            ep.x - size * Math.cos(angle - headAngle),
            ep.y - size * Math.sin(angle - headAngle)
        );
        ctx.moveTo(ep.x, ep.y);
        ctx.lineTo(
            ep.x - size * Math.cos(angle + headAngle),
            ep.y - size * Math.sin(angle + headAngle)
        );
        ctx.stroke();
        
        ctx.restore();
    }

    _drawOnlyArrowOnCanvas(ctx, sp, ep, size) {
        if (!ctx) return;
        
        ctx.save();
        const angle = Math.atan2(ep.y - sp.y, ep.x - sp.x);
        
        ctx.beginPath();
        ctx.moveTo(sp.x, sp.y);
        ctx.stroke();
        
        const headAngle = Math.PI / 6;
        ctx.beginPath();
        ctx.moveTo(ep.x, ep.y);
        ctx.lineTo(
            ep.x - size * Math.cos(angle - headAngle),
            ep.y - size * Math.sin(angle - headAngle)
        );
        ctx.moveTo(ep.x, ep.y);
        ctx.lineTo(
            ep.x - size * Math.cos(angle + headAngle),
            ep.y - size * Math.sin(angle + headAngle)
        );
        ctx.stroke();
        
        ctx.restore();
    }

    drawCircle(roi) {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const rr = roi.rr;
        const w = rr.size.width;
        const h = rr.size.height;
        const cx = rr.center.x;
        const cy = rr.center.y;
		const color = MV.Constants.Utils.getColorString(roi.color);
		ctx.save();
        if(!roi.holes || roi.holes.length === 0){
			ctx.beginPath();
			ctx.ellipse(cx, cy, w / 2, h / 2, 0, 0, 2 * Math.PI);
			
			if (this._isFill) {
				ctx.fillStyle = color;
				ctx.fill();
			}
			ctx.strokeStyle = color;
			ctx.lineWidth = this._drawLineWidth;
			ctx.stroke();
		}else{
			let path = new Path2D();
			path.ellipse(cx, cy, w / 2, h / 2, 0, 0, 2 * Math.PI);
			this.drawEraseHoles(roi,path);
		}
		ctx.restore();
    }

    drawEllipse(roi) {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const rr = roi.rr;
        const w = rr.size.width;
        const h = rr.size.height;
        const cx = rr.center.x;
        const cy = rr.center.y;
        const angle = rr.angle * Math.PI / 180;
		const color = MV.Constants.Utils.getColorString(roi.color);
		ctx.save();
        if(!roi.holes || roi.holes.length === 0){
			ctx.beginPath();
			ctx.ellipse(cx, cy, w / 2, h / 2, angle, 0, 2 * Math.PI);
			
			if (this._isFill) {
				ctx.fillStyle = color;
				ctx.fill();
			}
			ctx.strokeStyle = color;
			ctx.lineWidth = this._drawLineWidth;
			ctx.stroke();
		}else{
			let path = new Path2D();
			path.ellipse(cx, cy, w / 2, h / 2, angle, 0, 2 * Math.PI);
			this.drawEraseHoles(roi,path);
		}
        const ps = this.getEllipseModify(roi);
        if (ps.length > 0) {
            this.drawArrowOnCanvas(ctx, ps[0], ps[3], roi.arrowSize, roi.color, this._drawLineWidth);
        }
        ctx.restore();
    }

    drawRect1(roi) {
        const ctx = this._renderer.getContext();
        if (!ctx || roi.points.length < 2) return;
        
        const rect = MV.Constants.Utils.getRectByPoints(roi.points[0], roi.points[1]);
        
        const color = MV.Constants.Utils.getColorString(roi.color);
		ctx.save();
        if(!roi.holes || roi.holes.length === 0){
			if (this._isFill) {
				ctx.fillStyle = color;
				ctx.fillRect(rect.x, rect.y, rect.width, rect.height);
			}
			ctx.strokeStyle = color;
			ctx.lineWidth = this._drawLineWidth;
			ctx.strokeRect(rect.x, rect.y, rect.width, rect.height);
		}else{
			let path = new Path2D();
			path.rect(rect.x, rect.y, rect.width, rect.height);
			this.drawEraseHoles(roi,path);
		}
        ctx.restore();
    }

    drawPolygon(roi, isClose, lineWidth) {
        const ctx = this._renderer.getContext();
        if (!ctx || roi.points.length < 2) return;
       
        const color = MV.Constants.Utils.getColorString(roi.color);
		ctx.save();
		let noHole = isClose;
        if(!roi.holes || roi.holes.length === 0||!noHole){
			ctx.beginPath();
			ctx.moveTo(roi.points[0].x, roi.points[0].y);
			for (let i = 1; i < roi.points.length; i++) {
				ctx.lineTo(roi.points[i].x, roi.points[i].y);
			}
			if (isClose) {
				ctx.closePath();
				if (this._isFill) {
					ctx.fillStyle = color;
					ctx.fill();
				}
			}
			ctx.strokeStyle = color;
			ctx.lineWidth = lineWidth;
			ctx.lineCap = 'round';
			ctx.lineJoin = 'round';
			ctx.stroke();
		}else{
			let path = new Path2D();
			path.moveTo(roi.points[0].x, roi.points[0].y);
			for (let i = 1; i < roi.points.length; i++) {
				path.lineTo(roi.points[i].x, roi.points[i].y);
			}
			if (isClose) {
				path.closePath();
			}
			this.drawEraseHoles(roi,path);
		}
        
        ctx.restore();
    }

    drawRect2Image(roi) {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const ps = this.getRect2Modify(roi);
        ctx.save();
        const color = MV.Constants.Utils.getColorString(roi.color);
        if(!roi.holes || roi.holes.length === 0){
			ctx.beginPath();
			ctx.moveTo(ps[1].x, ps[1].y);
			ctx.lineTo(ps[3].x, ps[3].y);
			ctx.lineTo(ps[8].x, ps[8].y);
			ctx.lineTo(ps[6].x, ps[6].y);
			ctx.closePath();
			if (this._isFill) {
				ctx.fillStyle = color;
				ctx.fill();
			}
			ctx.strokeStyle = color;
			ctx.lineWidth = this._drawLineWidth;
			ctx.stroke();
		}else{
			let path = new Path2D();
			path.moveTo(ps[1].x, ps[1].y);
			path.lineTo(ps[3].x, ps[3].y);
			path.lineTo(ps[8].x, ps[8].y);
			path.lineTo(ps[6].x, ps[6].y);
			path.closePath();
			this.drawEraseHoles(roi,path);
		}
        
        if (ps.length > 0) {
            this.drawArrowOnCanvas(ctx, ps[0], ps[5], roi.arrowSize, roi.color, this._drawLineWidth);
        }
        
        ctx.restore();
    }

    drawRect2ImagePolygon(roi) {
        if (!roi.select || !this._isAltDown) return;
        
        // 如果 rr.size.width 为 0，则计算外接矩形
        if (!roi.rr.size.width && roi.points.length > 0) {
            roi.genRotate();
        }
        
        if (!roi.rr.size.width) return;
        
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        const ps = this.getRect2Modify(roi);
        
        ctx.save();
        ctx.setLineDash([5, 5]);
        ctx.strokeStyle = MV.Constants.Utils.getColorString(roi.color);
        ctx.lineWidth = this._drawLineWidth;
        
        ctx.beginPath();
        ctx.moveTo(ps[1].x, ps[1].y);
        ctx.lineTo(ps[3].x, ps[3].y);
        ctx.lineTo(ps[8].x, ps[8].y);
        ctx.lineTo(ps[6].x, ps[6].y);
        ctx.closePath();
        ctx.stroke();
        
        if (ps.length > 0) {
            this.drawArrowOnCanvas(ctx, ps[0], ps[5], roi.arrowSize, roi.color, this._drawLineWidth);
        }
        
        ctx.restore();
    }

    drawRegion(roi) {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        ctx.save();
        ctx.fillStyle = MV.Constants.Utils.getColorString(roi.color);
        
        if (roi.points.length >= 3) {
            ctx.beginPath();
            ctx.moveTo(roi.points[0].x, roi.points[0].y);
            for (let i = 1; i < roi.points.length; i++) {
                ctx.lineTo(roi.points[i].x, roi.points[i].y);
            }
            ctx.closePath();
            ctx.fill();
        }
        
        ctx.restore();
    }

    drawRegionRing(roi) {
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        if (!roi.rr || !roi.rr.center || !roi.rr.size || !roi.re) return;
        
        const color = MV.Constants.Utils.getColorString(roi.color);
        const delta = roi.re.delta;
        
        // 创建离屏 canvas
        const offscreenCanvas = document.createElement('canvas');
        offscreenCanvas.width = this._canvas.width;
        offscreenCanvas.height = this._canvas.height;
        const offCtx = offscreenCanvas.getContext('2d');
        
        offCtx.clearRect(0, 0, offscreenCanvas.width, offscreenCanvas.height);
        
        if (delta !== 0) {
            // 绘制圆环
            const path = this.getEllipseArcRing(roi);
            if (path && path.length > 0) {
                const windowPath = this.imageToWindowPolygon(path);
                
                offCtx.beginPath();
                offCtx.moveTo(windowPath[0].x, windowPath[0].y);
                for (let i = 1; i < windowPath.length; i++) {
                    offCtx.lineTo(windowPath[i].x, windowPath[i].y);
                }
                offCtx.closePath();
                offCtx.fillStyle = color;
                offCtx.fill();
            }
        } else {
            // 绘制扇形（delta=0时，只有轮廓）
            const path = this.getEllipseArcRect(roi);
            if (path && path.length > 0) {
                const windowPath = this.imageToWindowPolygon(path);
                
                offCtx.beginPath();
                offCtx.moveTo(windowPath[0].x, windowPath[0].y);
                for (let i = 1; i < windowPath.length; i++) {
                    offCtx.lineTo(windowPath[i].x, windowPath[i].y);
                }
                offCtx.closePath();
                offCtx.fillStyle = color;
                offCtx.fill();
            }
        }
        
        // 处理孔洞
        this.drawEraseHolesOnCanvas(offCtx, roi);
        
        // 将离屏 canvas 绘制到主 canvas
        ctx.save();
        ctx.drawImage(offscreenCanvas, 0, 0);
        
        // 绘制边框
        if (delta !== 0) {
            const path = this.getEllipseArcRing(roi);
            if (path && path.length > 0) {
                const windowPath = this.imageToWindowPolygon(path);
                ctx.strokeStyle = color;
                ctx.lineWidth = this._drawLineWidth;
                ctx.beginPath();
                ctx.moveTo(windowPath[0].x, windowPath[0].y);
                for (let i = 1; i < windowPath.length; i++) {
                    ctx.lineTo(windowPath[i].x, windowPath[i].y);
                }
                ctx.closePath();
                ctx.stroke();
            }
        } else {
            const path = this.getEllipseArcRect(roi);
            if (path && path.length > 0) {
                const windowPath = this.imageToWindowPolygon(path);
                ctx.strokeStyle = color;
                ctx.lineWidth = this._drawLineWidth;
                ctx.beginPath();
                ctx.moveTo(windowPath[0].x, windowPath[0].y);
                for (let i = 1; i < windowPath.length; i++) {
                    ctx.lineTo(windowPath[i].x, windowPath[i].y);
                }
                ctx.closePath();
                ctx.stroke();
            }
        }
        
        ctx.restore();
        
        // 绘制中心十字
        const c = { ...roi.rr.center };
        this.imageToWindowPoint(c);
        const as = { width: roi.arrowSize, height: roi.arrowSize };
        this.imageToWindowSize(as);
        this.drawCross(c, as.width, 0, roi.color, this._drawLineWidth);
        
        // 对于椭圆环，绘制方向箭头
        if (roi.shape === MV.Constants.ShapeDraw.EllipseRing) {
            const ps2 = this.getEllipseModifyImage(roi);
            const windowPs = this.imageToWindowPolygon(ps2);
            if (windowPs.length > 3) {
                ctx.save();
                this.drawArrowOnCanvas(ctx, windowPs[0], windowPs[3], as.width, roi.color, this._drawLineWidth);
                ctx.restore();
            }
        }
    }
    
    drawEraseHolesOnCanvas(offCtx, roi) {
        if (roi.shape === MV.Constants.ShapeDraw.RegionEdge || !roi.holes || roi.holes.length === 0) return;
        
        offCtx.globalCompositeOperation = 'destination-out';
        offCtx.fillStyle = '#000000';
        offCtx.strokeStyle = '#000000';
        
        // 构建孔洞路径：单点圆和多边形分开处理
        const singlePointPath = new Path2D();
        const polygonPath = new Path2D();
        let hasSinglePoint = false;
        let hasPolygon = false;
        
        for (const holePoints of roi.getHolesRef()) {
            if (holePoints.length > 0) {
                if (holePoints.length === 1) {
                    // 单点：绘制实心圆
                    const radius = roi.eraseWidth > 0 ? roi.eraseWidth / 2 : this._drawLineWidth;
                    const circlePath = new Path2D();
                    circlePath.arc(holePoints[0].x, holePoints[0].y, radius, 0, 2 * Math.PI);
                    singlePointPath.addPath(circlePath);
                    hasSinglePoint = true;
                } else {
                    // 多点：绘制多边形路径
                    const holePath = new Path2D();
                    holePath.moveTo(holePoints[0].x, holePoints[0].y);
                    for (let i = 1; i < holePoints.length; i++) {
                        holePath.lineTo(holePoints[i].x, holePoints[i].y);
                    }
                    if (roi.eraseWidth <= 0) {
                        holePath.closePath();
                    }
                    polygonPath.addPath(holePath);
                    hasPolygon = true;
                }
            }
        }
        
        // 绘制单点圆（使用 fill() 绘制实心圆）
        if (hasSinglePoint) {
            offCtx.fill(singlePointPath);
        }
        
        // 绘制多边形孔洞
        if (hasPolygon) {
            if (roi.eraseWidth <= 0) {
                offCtx.fill(polygonPath);
            } else {
                offCtx.lineWidth = roi.eraseWidth;
                offCtx.lineCap = 'round';
                offCtx.lineJoin = 'round';
                offCtx.stroke(polygonPath);
            }
        }
        
        offCtx.globalCompositeOperation = 'source-over';
    }
    
    drawEraseHoles(roi,path) {
		if (roi.shape === MV.Constants.ShapeDraw.RegionEdge || !roi.holes || roi.holes.length === 0) return;
		
		const ctx = this._renderer.getContext();
        if (!ctx) return;
		const color = MV.Constants.Utils.getColorString(roi.color);
		
		// 创建离屏 canvas，尺寸与主 canvas 一致
		const offscreenCanvas = document.createElement('canvas');
		offscreenCanvas.width = this._canvas.width;
		offscreenCanvas.height = this._canvas.height;
		const offCtx = offscreenCanvas.getContext('2d');
		
		// 确保离屏 canvas 初始状态是透明的
		offCtx.clearRect(0, 0, offscreenCanvas.width, offscreenCanvas.height);
		
		// 在离屏 canvas 上绘制 ROI 形状
		if (this._isFill) {
			offCtx.fillStyle = color;
			offCtx.fill(path);
		}
		offCtx.strokeStyle = color;
		offCtx.lineWidth = this._drawLineWidth;
		offCtx.stroke(path);
		
		// 构建孔洞路径：单点圆和多边形分开处理
		// 单点圆用 fill() 绘制实心圆，多边形用 stroke() 绘制
		const singlePointPath = new Path2D();  // 单点圆路径，用 fill() 绘制
		const polygonPath = new Path2D();      // 多边形路径，用 stroke() 或 fill() 绘制
		let hasSinglePoint = false;
		let hasPolygon = false;
		
		for (const holePoints of roi.getHolesRef()) {
			if (holePoints.length > 0) {
				if (holePoints.length === 1) {
					// 单点：绘制实心圆
					// 由于 stroke() 对 arc 路径会绘制圆环，改用 fill() 直接填充
					const radius = roi.eraseWidth > 0 ? roi.eraseWidth / 2 : this._drawLineWidth;
					// 为每个单点圆创建独立的 Path2D，避免 arc() 之间自动连接线导致填充异常
					const circlePath = new Path2D();
					circlePath.arc(holePoints[0].x, holePoints[0].y, radius, 0, 2 * Math.PI);
					singlePointPath.addPath(circlePath);
					hasSinglePoint = true;
				} else {
					// 多点：绘制多边形路径
					const holePath = new Path2D();
					holePath.moveTo(holePoints[0].x, holePoints[0].y);
					for (let i = 1; i < holePoints.length; i++) {
						holePath.lineTo(holePoints[i].x, holePoints[i].y);
					}
					if (roi.eraseWidth <= 0) {
						holePath.closePath();
					}
					polygonPath.addPath(holePath);
					hasPolygon = true;
				}
			}
		}
		
		// 使用 destination-out 在离屏 canvas 上"挖掉"孔洞
		offCtx.globalCompositeOperation = 'destination-out';
		offCtx.fillStyle = '#000000';
		offCtx.strokeStyle = '#000000';
		
		// 绘制单点圆（使用 fill() 绘制实心圆）
		if (hasSinglePoint) {
			offCtx.fill(singlePointPath);
		}
		
		// 绘制多边形孔洞
		if (hasPolygon) {
			if (roi.eraseWidth <= 0) {
				offCtx.fill(polygonPath);
			} else {
				offCtx.lineWidth = roi.eraseWidth;
				offCtx.lineCap = 'round';
				offCtx.lineJoin = 'round';
				offCtx.stroke(polygonPath);
			}
		}
		
		// 将离屏 canvas 绘制到主 canvas，确保使用默认合成模式
		ctx.save();
		ctx.globalCompositeOperation = 'source-over';
		ctx.drawImage(offscreenCanvas, 0, 0);
		ctx.restore();
	}

    getDrawPolyLineWidth(roi, isTemp) {
        let isDrawLine = false;
        if (isTemp) {
            isDrawLine = this._isEraseMode && roi.eraseWidth < 1;
        } else {
            isDrawLine = roi.edgeLineWidth <= 1;
        }
        
        if (!isDrawLine) {
            let lineWidth = roi.edgeLineWidth;
            if (this._isEraseMode && isTemp) {
                lineWidth = roi.eraseWidth;
            }
            return this.imageToWindowDouble(lineWidth);
        }
        return 1;
    }

    getRect2Modify(roi) {
        const roi2 = this.windowToImage(roi);
        const m = this.getRect2ModifyImage(roi2);
		return this.imageToWindowPolygon(m);
    }

    getRect2ModifyImage(roi) {
        const p1 = { x: 0, y: 0 };
        const p2 = { x: -1, y: -1 };
        const p3 = { x: 0, y: -1 };
        const p4 = { x: 1, y: -1 };
        const p5 = { x: -1, y: 0 };
        const p6 = { x: 1, y: 0 };
        const p7 = { x: -1, y: 1 };
        const p8 = { x: 0, y: 1 };
        const p9 = { x: 1, y: 1 };
        const p10 = { x: 0.5, y: 0 };
        
        const ps = [p1, p2, p3, p4, p5, p6, p7, p8, p9, p10];
        
        const helper = MV.TransformHelper.genTransform(roi.rr.center, { width: roi.rr.size.width / 2, height: roi.rr.size.height / 2 }, roi.rr.angle);
        const mapped = helper.map(ps);
        
        return mapped;
    }

    getEllipseModify(roi) {
        const roi2 = this.windowToImage(roi);
        const m = this.getEllipseModifyImage(roi2);
		return this.imageToWindowPolygon(m);
    }

    getEllipseModifyImage(roi) {
        const p1 = { x: 0, y: 0 };
        const p3 = { x: 0, y: -1 };
        const p5 = { x: -1, y: 0 };
        const p6 = { x: 1, y: 0 };
        const p8 = { x: 0, y: 1 };
        const p10 = { x: 0.5, y: 0 };
        
        const ps = [p1, p3, p5, p6, p8, p10];
        
        const helper = MV.TransformHelper.genTransform(roi.rr.center, { width: roi.rr.size.width / 2, height: roi.rr.size.height / 2 }, roi.rr.angle);
        const mapped = helper.map(ps);
        
        return mapped;
    }

    getEllipseRect(roi) {
        const roi2 = this.windowToImage(roi);
        
        const rect = {
            x: -1,
            y: -1,
            width: 2,
            height: 2
        };
        
        const helper = MV.TransformHelper.genTransform(roi2.rr.center, { width: roi2.rr.size.width / 2, height: roi2.rr.size.height / 2 }, -roi2.rr.angle);
        
        return [
            { x: rect.x, y: rect.y },
            { x: rect.x + rect.width, y: rect.y },
            { x: rect.x + rect.width, y: rect.y + rect.height },
            { x: rect.x, y: rect.y + rect.height }
        ];
    }

    getEllipseArcRect(roi) {
        // 参考C++代码：单位圆/扇形，然后缩放变换
        const ret = { x: -1.0, y: -1.0, width: 2.0, height: 2.0 };
        const startAngle = roi.re.startAngle;
        const endAngle = roi.re.endAngle;
        const deltaAngle = endAngle - startAngle;
        
        const points = [];
        const steps = 72;
        
        if (deltaAngle >= 360.0) {
            // 完整圆
            for (let i = 0; i <= steps; i++) {
                const angle = (2 * Math.PI * i / steps);
                const x = ret.x + ret.width / 2 + (ret.width / 2) * Math.cos(angle);
                const y = ret.y + ret.height / 2 + (ret.height / 2) * Math.sin(angle);
                points.push({ x, y });
            }
        } else {
            // 扇形：从中心开始，画弧，回到中心
            points.push({ x: 0, y: 0 }); // 中心
            
            const startRad = MV.CameraForm.getRad(startAngle);
            const endRad = MV.CameraForm.getRad(endAngle);
            
            for (let i = 0; i <= steps; i++) {
                const angle = startRad + ((endRad - startRad) * i / steps);
                const x = ret.x + ret.width / 2 + (ret.width / 2) * Math.cos(angle);
                const y = ret.y + ret.height / 2 + (ret.height / 2) * Math.sin(angle);
                points.push({ x, y });
            }
            
            points.push({ x: 0, y: 0 }); // 回到中心
        }
        
        // 变换：使用正角度（与椭圆控制点一致）
        const helper = MV.TransformHelper.genTransform(roi.rr.center, { width: roi.rr.size.width / 2, height: roi.rr.size.height / 2 }, roi.rr.angle);
        return helper.map(points);
    }

    getEllipseArcRing(roi) {
        const w = roi.rr.size.width;
        const h = roi.rr.size.height;
        const delta = roi.re.delta;
        const w2 = w + 2 * delta;
        const h2 = h + 2 * delta;
        
        const ret1 = { x: -w / 2, y: -h / 2, width: w, height: h };
        const ret2 = { x: -w2 / 2, y: -h2 / 2, width: w2, height: h2 };
        
        const startAngle = roi.re.startAngle;
        const endAngle = roi.re.endAngle;
        const deltaAngle = endAngle - startAngle;
        
        const points = [];
        const steps = 72;
        
        if (deltaAngle >= 360.0) {
            // 完整圆环：外椭圆逆时针，内椭圆顺时针（形成环形）
            // 外椭圆（逆时针）
            for (let i = 0; i <= steps; i++) {
                const angle = (2 * Math.PI * i / steps);
                const x = ret2.x + ret2.width / 2 + (ret2.width / 2) * Math.cos(angle);
                const y = ret2.y + ret2.height / 2 + (ret2.height / 2) * Math.sin(angle);
                points.push({ x, y });
            }
            // 内椭圆（顺时针，反向）
            for (let i = steps; i >= 0; i--) {
                const angle = (2 * Math.PI * i / steps);
                const x = ret1.x + ret1.width / 2 + (ret1.width / 2) * Math.cos(angle);
                const y = ret1.y + ret1.height / 2 + (ret1.height / 2) * Math.sin(angle);
                points.push({ x, y });
            }
        } else {
            // 部分圆弧环
            const startRad = MV.CameraForm.getRad(startAngle);
            const endRad = MV.CameraForm.getRad(endAngle);
            
            // 内椭圆弧起点
            const p0x = ret1.x + ret1.width / 2 + (ret1.width / 2) * Math.cos(startRad);
            const p0y = ret1.y + ret1.height / 2 + (ret1.height / 2) * Math.sin(startRad);
            points.push({ x: p0x, y: p0y });
            
            // 内椭圆弧（从startAngle到endAngle）
            for (let i = 0; i <= steps; i++) {
                const angle = startRad + ((endRad - startRad) * i / steps);
                const x = ret1.x + ret1.width / 2 + (ret1.width / 2) * Math.cos(angle);
                const y = ret1.y + ret1.height / 2 + (ret1.height / 2) * Math.sin(angle);
                points.push({ x, y });
            }
            
            // 连接到外椭圆弧终点
            const p2x = ret2.x + ret2.width / 2 + (ret2.width / 2) * Math.cos(endRad);
            const p2y = ret2.y + ret2.height / 2 + (ret2.height / 2) * Math.sin(endRad);
            points.push({ x: p2x, y: p2y });
            
            // 外椭圆弧（从endAngle反向到startAngle）
            for (let i = steps; i >= 0; i--) {
                const angle = startRad + ((endRad - startRad) * i / steps);
                const x = ret2.x + ret2.width / 2 + (ret2.width / 2) * Math.cos(angle);
                const y = ret2.y + ret2.height / 2 + (ret2.height / 2) * Math.sin(angle);
                points.push({ x, y });
            }
            
            // 连接回内椭圆弧起点
            points.push({ x: p0x, y: p0y });
        }
        
        // 变换：使用正角度（与椭圆控制点一致）
        const helper = MV.TransformHelper.genTransform(roi.rr.center, { width: 1, height: 1 }, roi.rr.angle);
        return helper.map(points);
    }

    genROIModifyControl(roi, isCircle) {
        if (!roi.select) return;
        
        const ctx = this._renderer.getContext();
        if (!ctx) return;
        
        ctx.save();
        
        ctx.strokeStyle = MV.Constants.Utils.getColorString(roi.color);
        ctx.lineWidth = this._drawLineWidth;
        
        for (const mp of roi.modifyPoints) {
            const x = mp.point.x - this._ctrlRectSize;
            const y = mp.point.y - this._ctrlRectSize;
            const size = this._ctrlRectSize * 2;
            
            const isCenter = mp.flag === MV.Constants.ModifyFlag.MoveCenter;
            const isScale = mp.flag === MV.Constants.ModifyFlag.Scale;
            const isAngle = mp.flag === MV.Constants.ModifyFlag.Angle;
            
            ctx.beginPath();
            if (isCircle || isCenter) {
                ctx.arc(mp.point.x, mp.point.y, this._ctrlRectSize, 0, 2 * Math.PI);
            } else if (isAngle||isScale) {
                ctx.save();
                ctx.translate(mp.point.x, mp.point.y);
                ctx.rotate(roi.rr.angle * Math.PI / 180);
                ctx.strokeRect(-this._ctrlRectSize, -this._ctrlRectSize, size, size);
                ctx.restore();
            }else{
                ctx.strokeRect(x, y, size, size);
            }
            ctx.stroke();
        }
        
        ctx.restore();
    }

    getROIModifyPoints(roi) {
        roi.modifyPoints = [];
        
        if (!roi.rr || !roi.rr.center || !roi.rr.size) {
            return;
        }
        
        if (roi.isMorePoint() && roi.pointsSelected.length > 0) {
            const size = roi.points.length;
            if (size < 2) return;
            
            for (let i = 0; i < size; i++) {
                if (roi.pointsSelected.includes(i)) {
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, roi.points[i], i));
                }
            }
            return;
        }
        
        switch (roi.shape) {
            case MV.Constants.ShapeDraw.Point:
                if (roi.points.length > 0) {
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, roi.points[0]));
                }
                break;
                
            case MV.Constants.ShapeDraw.Circle:
                {
                    const rect = roi.rr.boundRect();
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, roi.rr.center));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Scale, { x: rect.center.x, y: rect.top }));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Scale, { x: rect.right, y: rect.center.y }));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Scale, { x: rect.center.x, y: rect.bottom }));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Scale, { x: rect.left, y: rect.center.y }));
                }
                break;
                
            case MV.Constants.ShapeDraw.CircleRing:
            case MV.Constants.ShapeDraw.Arc:
                {
                    // 检查 rr 和 re 是否有效
                    if (!roi.rr || !roi.rr.center || !roi.rr.size || !roi.re) break;
                    
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, roi.rr.center));
                    
                    // 使用正角度变换（与 getEllipseArcRing 一致）
                    const helper = MV.TransformHelper.genTransform(
                        roi.rr.center, 
                        { width: roi.rr.size.width / 2, height: roi.rr.size.height / 2 }, 
                        roi.rr.angle
                    );
                    
                    // 起始角度控制点
                    const startRad = MV.CameraForm.getRad(roi.re.startAngle);
                    const p1 = helper.map([{ x: Math.cos(startRad), y: Math.sin(startRad) }])[0];
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Angle, p1));
                    
                    // 结束角度控制点（如果是360度完整圆环，偏移一点以避免重叠）
                    let endAngle = roi.re.endAngle;
                    if (Math.abs(endAngle - roi.re.startAngle - 360) < 1 || Math.abs(endAngle - roi.re.startAngle) < 1) {
                        endAngle = roi.re.startAngle + 350;
                    }
                    const endRad = MV.CameraForm.getRad(endAngle);
                    const p2 = helper.map([{ x: Math.cos(endRad), y: Math.sin(endRad) }])[0];
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Angle, p2));
                    
                    // 拉伸控制点：在中间角度位置
                    const midAngle = (roi.re.startAngle + endAngle) / 2;
                    const midRad = MV.CameraForm.getRad(midAngle);
                    const p3 = helper.map([{ x: Math.cos(midRad), y: Math.sin(midRad) }])[0];
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Scale, p3));
                }
                break;
                
            case MV.Constants.ShapeDraw.Ellipse:
                {
                    const ps = this.getEllipseModifyImage(roi);
                    if (ps.length > 5) {
                        for (let i = 0; i < ps.length; i++) {
                            let flag = MV.Constants.ModifyFlag.Scale;
                            if (i === 0) flag = MV.Constants.ModifyFlag.MoveCenter;
                            else if (i === 5) flag = MV.Constants.ModifyFlag.Angle;
                            roi.modifyPoints.push(new MV.ROIData.ModifyPoint(flag, ps[i]));
                        }
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.EllipseRing:
                {
                    // 检查 rr 和 re 是否有效
                    if (!roi.rr || !roi.rr.center || !roi.rr.size || !roi.re) break;
                    
                    // 使用正角度变换（与 getEllipseArcRing 一致）
                    const helper = MV.TransformHelper.genTransform(
                        roi.rr.center, 
                        { width: roi.rr.size.width / 2, height: roi.rr.size.height / 2 }, 
                        roi.rr.angle
                    );
                    
                    const ps = this.getEllipseModifyImage(roi);
                    if (ps.length > 5) {
                        for (let i = 0; i < ps.length; i++) {
                            let flag = MV.Constants.ModifyFlag.Scale;
                            if (i === 0) flag = MV.Constants.ModifyFlag.MoveCenter;
                            else if (i === 5) flag = MV.Constants.ModifyFlag.Angle;
                            roi.modifyPoints.push(new MV.ROIData.ModifyPoint(flag, ps[i]));
                        }
                    }
                    
                    // 起始角度控制点
                    const startRad = MV.CameraForm.getRad(roi.re.startAngle);
                    const ps1 = helper.map([{ x: Math.cos(startRad), y: Math.sin(startRad) }])[0];
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Angle, ps1));
                    
                    // 结束角度控制点
                    const endRad = MV.CameraForm.getRad(roi.re.endAngle);
                    const ps2 = helper.map([{ x: Math.cos(endRad), y: Math.sin(endRad) }])[0];
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.Angle, ps2));
                }
                break;
                
            case MV.Constants.ShapeDraw.Line:
                if (roi.points.length > 1) {
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, 
                        { x: (roi.points[0].x + roi.points[1].x) / 2, y: (roi.points[0].y + roi.points[1].y) / 2 }));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, roi.points[0]));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, roi.points[1]));
                }
                break;
                
            case MV.Constants.ShapeDraw.HLine:
                if (roi.points.length > 0) {
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, roi.points[0]));
                }
                break;
                
            case MV.Constants.ShapeDraw.VLine:
                if (roi.points.length > 0) {
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, roi.points[0]));
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect1:
                if (roi.points.length > 1) {
                    const rect = MV.Constants.Utils.getRectByPoints(roi.points[0], roi.points[1]);
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, rect.center));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, rect));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, { x: rect.right, y: rect.top }));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, { x: rect.right, y: rect.bottom }));
                    roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, { x: rect.left, y: rect.bottom }));
                }
                break;
                
            case MV.Constants.ShapeDraw.Any:
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.PolygonEdge:
            case MV.Constants.ShapeDraw.Polygon:
                {
                    const size = roi.points.length;
                    if (size === 0) return;
                    
                    // 如果按下了 Alt 键且 rr.size.width 为 0，则计算外接矩形
                    if (this._isAltDown && !roi.rr.size.width && size > 0) {
                        roi.genRotate();
                    }
                    
                    let c;
                    if (size === 1) c = { ...roi.points[0] };
                    else if (size === 2) c = { x: (roi.points[0].x + roi.points[1].x) / 2, y: (roi.points[0].y + roi.points[1].y) / 2 };
                    else c = this.getBoundingRect(roi.points).center;
                    
                    if (!roi.rr.size.width || !this._isAltDown) {
                        roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MoveCenter, c));
                    } else {
                        const ps = this.getRect2ModifyImage(roi);
                        if (ps.length > 9) {
                            for (let i = 0; i < ps.length; i++) {
                                let flag = MV.Constants.ModifyFlag.Scale;
                                if (i === 0) flag = MV.Constants.ModifyFlag.MoveCenter;
                                else if (i === 9) flag = MV.Constants.ModifyFlag.Angle;
                                roi.modifyPoints.push(new MV.ROIData.ModifyPoint(flag, ps[i]));
                            }
                        }
                    }
                    
                    for (const ps of roi.points) {
                        roi.modifyPoints.push(new MV.ROIData.ModifyPoint(MV.Constants.ModifyFlag.MovePoint, ps));
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect2:
                {
                    const ps = this.getRect2ModifyImage(roi);
                    if (ps.length > 9) {
                        for (let i = 0; i < ps.length; i++) {
                            let flag = MV.Constants.ModifyFlag.Scale;
                            if (i === 0) flag = MV.Constants.ModifyFlag.MoveCenter;
                            else if (i === 9) flag = MV.Constants.ModifyFlag.Angle;
                            roi.modifyPoints.push(new MV.ROIData.ModifyPoint(flag, ps[i]));
                        }
                    }
                }
                break;
        }
    }

    getBoundingRect(points) {
        if (!points || points.length === 0) {
            return { x: 0, y: 0, width: 0, height: 0, center: { x: 0, y: 0 }, left: 0, top: 0, right: 0, bottom: 0 };
        }
        
        let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
        for (const p of points) {
            minX = Math.min(minX, p.x);
            minY = Math.min(minY, p.y);
            maxX = Math.max(maxX, p.x);
            maxY = Math.max(maxY, p.y);
        }
        
        return {
            x: minX,
            y: minY,
            width: maxX - minX,
            height: maxY - minY,
            center: { x: (minX + maxX) / 2, y: (minY + maxY) / 2 },
            left: minX,
            top: minY,
            right: maxX,
            bottom: maxY
        };
    }

    isInPrevOrNextRegion(cur) {
        if (this._drawState !== MV.Constants.DrawState.None) {
            return MV.Constants.BrowseMode.NoneBrowse;
        }
        
        const w = this._window.width;
        const offset = w / 20;
        const center = { x: this._window.x + w / 2, y: this._window.y + this._window.height / 2 };
        
        const p = { x: offset, y: center.y };
        const n = { x: w - offset, y: center.y };
        
        const pd = MV.CameraForm.distancePP(p, cur);
        const nd = MV.CameraForm.distancePP(n, cur);
        
        if (pd < offset) return MV.Constants.BrowseMode.PrevBrowse;
        if (nd < offset) return MV.Constants.BrowseMode.NextBrowse;
        return MV.Constants.BrowseMode.NoneBrowse;
    }

    checkPrevAndNextArrowRegion(cur) {
        const bm = this.isInPrevOrNextRegion(cur);
        this._prevArrow = bm === MV.Constants.BrowseMode.PrevBrowse;
        this._nextArrow = bm === MV.Constants.BrowseMode.NextBrowse;
    }
    
    setPrevArrow(show) {
        this._prevArrow = show;
    }
    
    setNextArrow(show) {
        this._nextArrow = show;
    }
    
    setArrowState(hasPrev, hasNext) {
        this._prevArrow = hasPrev;
        this._nextArrow = hasNext;
    }

    _onMouseDown(e) {
        this._canvas.focus();
        
        if (this._mouseDoublePressed) {
            this._showMenu = true;
            this._mouseDoublePressed = false;
        }
        
        const rect = this._canvas.getBoundingClientRect();
        const x = e.clientX - rect.left;
        const y = e.clientY - rect.top;
        
        this._mouseDownPos = { x, y };
        this._mouseLeftDown = e.button === 0;
        this._mouseMiddleDown = e.button === 1;
        
        if (this._mouseLeftDown) {
            if (this._drawState === MV.Constants.DrawState.None) {
                const bm = this.isInPrevOrNextRegion(this._mouseDownPos);
                if (bm !== MV.Constants.BrowseMode.NoneBrowse) {
                    this._emitBrowse(bm === MV.Constants.BrowseMode.NextBrowse);
                    return;
                }
                
                let roi = this.testModify(this._mouseDownPos);
                if (roi != null) {
                    this._lastModifyROI = roi;
                    this.modifyStart();
                    this._emitSelectIndexROIChange();
                } else {
                    this._drawTempRect = MV.Constants.Utils.getRectByPoints(this._mouseDownPos, this._mouseDownPos);
                }
            } else if (this._drawState === MV.Constants.DrawState.Draw) {
                this.drawStart();
            } else if (this._drawState === MV.Constants.DrawState.Move) {
                this.moveImageStart();
            } else if (this._drawState === MV.Constants.DrawState.StartMoveROI) {
                this._drawState = MV.Constants.DrawState.MoveROI;
            } else if (this._drawState === MV.Constants.DrawState.StartModifyROI) {
                let roi = this.testModify(this._mouseDownPos);
                if (roi != null) {
                    this._lastModifyROI = roi;
                    this._drawState = MV.Constants.DrawState.Modify;
                    this._emitSelectIndexROIChange();
                } else {
                    this._drawState = MV.Constants.DrawState.None;
                    this._canvas.style.cursor = 'default';
                }
            } else if (this._drawState === MV.Constants.DrawState.Measure) {
                this._drawLine = {
                    p1: { ...this._mouseDownPos },
                    p2: { ...this._mouseDownPos }
                };
            } else if (this._drawState === MV.Constants.DrawState.Zoom) {
                this._drawTempRect = MV.Constants.Utils.getRectByPoints(this._mouseDownPos, this._mouseDownPos);
            } else {
                this._canvas.style.cursor = 'default';
                this._drawState = MV.Constants.DrawState.None;
                this._drawTempRect = MV.Constants.Utils.getRectByPoints(this._mouseDownPos, this._mouseDownPos);
            }
        } else if (this._mouseMiddleDown) {
            this._canvas.style.cursor = 'grabbing';
            this.moveImageStart();
        }
        
        this.update();
        this._lastMousePos = { ...this._mouseDownPos };
    }

    _onMouseMove(e) {
        const rect = this._canvas.getBoundingClientRect();
        const x = e.clientX - rect.left;
        const y = e.clientY - rect.top;
        
        this._mouseMovePos = { x, y };
        
        if (this._mouseLeftDown) {
            if (this._drawState === MV.Constants.DrawState.Modify) {
                this.modifyMove();
            } else if (this._drawState === MV.Constants.DrawState.Draw) {
                this.drawMove();
            } else if (this._drawState === MV.Constants.DrawState.Move) {
                this.moveImageImpl();
            } else if (this._drawState === MV.Constants.DrawState.MoveROI) {
                this.moveROIImpl();
            } else if (this._drawState === MV.Constants.DrawState.Measure) {
                this._drawLine.p1 = { ...this._mouseDownPos };
                this._drawLine.p2 = { ...this._mouseMovePos };
            } else {
                this._drawTempRect = MV.Constants.Utils.getRectByPoints(this._mouseDownPos, this._mouseMovePos);
            }
        } else if (this._mouseMiddleDown) {
            this.moveImageImpl();
        }
        
        this.checkPrevAndNextArrowRegion(this._mouseMovePos);
        this.getInfo();
        this.update();
        this._lastMousePos = { ...this._mouseMovePos };
    }

    _onMouseUp(e) {
        const rect = this._canvas.getBoundingClientRect();
        const x = e.clientX - rect.left;
        const y = e.clientY - rect.top;
        
        this._mouseUpPos = { x, y };
        
        if (this._mouseLeftDown) {
            if (this._drawState === MV.Constants.DrawState.Modify) {
                this.modifyEnd();
            } else if (this._drawState === MV.Constants.DrawState.Move) {
                this.moveImageEnd();
            } else if (this._drawState === MV.Constants.DrawState.MoveROI) {
                this._canvas.style.cursor = 'default';
                this._drawState = MV.Constants.DrawState.None;
            } else if (this._drawState === MV.Constants.DrawState.Measure) {
                this._canvas.style.cursor = 'default';
                this._drawState = MV.Constants.DrawState.None;
                this._drawLine = null;
            } else if (this._drawState === MV.Constants.DrawState.Zoom) {
                this.zoomImageEnd();
            } else {
                this.selectROI(e.shiftKey);
                const rect2 = { ...this._drawTempRect };
                this.windowToImageRect(rect2);
                this._emitGetTempRect(rect2);
                this._drawTempRect = { x: 0, y: 0, width: 0, height: 0 };
            }
            this._mouseLeftDown = false;
        } else if (e.button === 2) {
            if (this._drawState === MV.Constants.DrawState.Modify) {
                this.modifyEnd();
            } else if (this._drawState === MV.Constants.DrawState.Draw) {
                this.drawEnd();
            } else {
                this._drawTempRect = { x: 0, y: 0, width: 0, height: 0 };
            }
        } else if (this._mouseMiddleDown) {
            this._mouseMiddleDown = false;
            this.restoreCursor();
        }
        
        this.update();
        this._lastMousePos = { ...this._mouseUpPos };
    }

    _onDoubleClick(e) {
        if (e.button !== 2) return;
        
        if (this._drawState === MV.Constants.DrawState.Draw) {
            this._mouseDoublePressed = true;
            this.endDraw();
            this._showMenu = false;
        }
    }

    _onWheel(e) {
        e.preventDefault();
        
        let delta = e.deltaY;
        let scale = 1.0;
        
        if (delta >= 100) scale = 0.9;
        else if (delta <= -100) scale = 1 / 0.9;
        
        const rect = this._canvas.getBoundingClientRect();
        const cur = { x: e.clientX - rect.left, y: e.clientY - rect.top };
        
        this.zoomImage(scale, cur);
    }

    _onContextMenu(e) {
        e.preventDefault();
        
        if (!this._showMenu) {
            this._showMenu = true;
            return;
        }
        
        this._emitContextMenu(e.clientX, e.clientY);
    }

    _onKeyDown(e) {
        if (e.altKey) {
            this._isAltDown = true;
        }
        
        if (e.ctrlKey) {
            switch (e.key) {
                case 'ArrowLeft':
                    this.moveROI(-this._distanceMove, 0);
                    break;
                case 'ArrowRight':
                    this.moveROI(this._distanceMove, 0);
                    break;
                case 'ArrowUp':
                    this.moveROI(0, -this._distanceMove);
                    break;
                case 'ArrowDown':
                    this.moveROI(0, this._distanceMove);
                    break;
            }
        } else if (e.shiftKey) {
            switch (e.key) {
                case 'ArrowLeft':
                    this.copyROI();
                    this.moveROI(-this._distanceMove, 0);
                    break;
                case 'ArrowRight':
                    this.copyROI();
                    this.moveROI(this._distanceMove, 0);
                    break;
                case 'ArrowUp':
                    this.copyROI();
                    this.moveROI(0, -this._distanceMove);
                    break;
                case 'ArrowDown':
                    this.copyROI();
                    this.moveROI(0, this._distanceMove);
                    break;
                default:
                    this.moveImage();
                    break;
            }
        }
    }

    _onKeyUp(e) {
        if (!e.altKey) {
            this._isAltDown = false;
        }
    }

    getInfo() {
        if (!this._image) return;
        
        let pos = { ...this._mouseMovePos };
        this.windowToImagePoint(pos);
        
        if (pos.x < 0 || pos.y < 0 || pos.x > this._image.width - 1 || pos.y > this._image.height - 1) {
            return;
        }
        
        let info = `ImageInfo:(Width,Height)=(${this._image.width},${this._image.height}),(X,Y)=(${pos.x.toFixed(1)},${pos.y.toFixed(1)})`;
        
        if (this._imageElement) {
            try {
                // 使用缓存的像素 canvas 或创建新的
                if (!this._pixelCanvas) {
                    this._pixelCanvas = document.createElement('canvas');
                    this._pixelCtx = this._pixelCanvas.getContext('2d', { willReadFrequently: true });
                }
                
                // 检查是否需要更新缓存的像素数据
                if (this._pixelCanvas.width !== this._imageElement.width || 
                    this._pixelCanvas.height !== this._imageElement.height ||
                    this._pixelCanvas._lastImageSrc !== this._imageElement.src) {
                    this._pixelCanvas.width = this._imageElement.width;
                    this._pixelCanvas.height = this._imageElement.height;
                    this._pixelCtx.drawImage(this._imageElement, 0, 0);
                    this._pixelCanvas._lastImageSrc = this._imageElement.src;
                }
                
                const px = Math.floor(pos.x);
                const py = Math.floor(pos.y);
                if (px >= 0 && py >= 0 && px < this._pixelCanvas.width && py < this._pixelCanvas.height) {
                    const pixel = this._pixelCtx.getImageData(px, py, 1, 1).data;
                    info += `,(R,G,B)=(${pixel[0]},${pixel[1]},${pixel[2]})`;
                }
            } catch (err) {
                console.error('Error getting pixel info:', err);
            }
        }
        
        this._emitGetDisplayInfo(info);
    }

    testModify(p) {
        if (this._selectROIs.length === 0) return null;
        
        let pt = { ...p };
        this.windowToImagePoint(pt);
        const size = this._ctrlRectSize;
        
        for (const it of this._selectROIs) {
            this.getROIModifyPoints(it);
            
            let s = { width: size, height: size };
            this.windowToImageSize(s);
            const w = s.width;
            const h = s.height;
            
            let idx = 0;
            for (const mp of it.modifyPoints) {
                const x = mp.point.x - w;
                const y = mp.point.y - h;
                const gen = { x, y, width: w * 2, height: h * 2 };
                
                if (pt.x >= gen.x && pt.x <= gen.x + gen.width && pt.y >= gen.y && pt.y <= gen.y + gen.height) {
                    let roi = it;
                    roi.modifyIndex = idx;
                    this.clearSelectOtherROI(roi);
                    return roi;
                }
                idx++;
            }
        }
        
        return null;
    }

    testSelectROI(src) {
        let roi = this.imageToWindow(src.clone());
        src.pointsSelected = [];
        const size = roi.points.length;  
        let bound = null;
        
        switch (roi.shape) {
            case MV.Constants.ShapeDraw.Circle:
            case MV.Constants.ShapeDraw.Ellipse:
            case MV.Constants.ShapeDraw.Arc:
            case MV.Constants.ShapeDraw.CircleRing:
            case MV.Constants.ShapeDraw.EllipseRing:
                {
                    const r = roi.rr.boundRect();
                    bound = this.createEllipsePath(r.center.x, r.center.y, r.width / 2, r.height / 2);
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect2:
                {
                    const polygon = this.getRect2Modify(roi);
                    const ps = [polygon[1], polygon[3], polygon[8], polygon[6]];
                    bound = this.createPolygonPath(ps);
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect1:
                {
					if (size < 2) 
						return false;
                    const rect = MV.Constants.Utils.getRectByPoints(roi.points[0], roi.points[1]);
                    bound = this.createRectPath(rect);
                }
                break;
                
            case MV.Constants.ShapeDraw.Line:
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.PolygonEdge:
                if (size >= 1) {
                    bound = this.createPolygonPath(roi.points);
                }
                break;
                
            default:
                if (size >= 1) {
                    bound = this.createPolygonPath(roi.points);
                }
                break;
        }
        
        if (!bound) return false;
        
        const tempRect = this._drawTempRect;
        if (!tempRect.width && !tempRect.height) {
            return false;
        }
        
        return this.pathIntersectsRect(bound, tempRect);
    }

    createRectPath(rect) {
        return [
            { x: rect.x, y: rect.y },
            { x: rect.x + rect.width, y: rect.y },
            { x: rect.x + rect.width, y: rect.y + rect.height },
            { x: rect.x, y: rect.y + rect.height }
        ];
    }

    createEllipsePath(cx, cy, rx, ry) {
        const points = [];
        const steps = 36;
        for (let i = 0; i <= steps; i++) {
            const angle = (2 * Math.PI * i) / steps;
            points.push({
                x: cx + rx * Math.cos(angle),
                y: cy + ry * Math.sin(angle)
            });
        }
        return points;
    }

    createPolygonPath(points) {
        return points;
    }
	lineIntersectsLine(a, b, c, d) {
		const det = (b.x - a.x) * (d.y - c.y) - (b.y - a.y) * (d.x - c.x);
		if (det === 0) return false;

		const lambda = ((d.y - c.y) * (d.x - a.x) + (c.x - d.x) * (d.y - a.y)) / det;
		const gamma = ((a.y - b.y) * (d.x - a.x) + (b.x - a.x) * (d.y - a.y)) / det;
		return (0 < lambda && lambda < 1) && (0 < gamma && gamma < 1);
	}
	isPointInPolygon(point, polygon) {
		let inside = false;
		for (let i = 0, j = polygon.length - 1; i < polygon.length; j = i++) {
			const xi = polygon[i].x, yi = polygon[i].y;
			const xj = polygon[j].x, yj = polygon[j].y;

			const intersect = ((yi > point.y) !== (yj > point.y))
				&& (point.x < (xj - xi) * (point.y - yi) / (yj - yi) + xi);
			if (intersect) inside = !inside;
		}
		return inside;
	}
    pathIntersectsRect(path, rect) {
        if (path.length === 0) return false;

		const left = rect.x;
		const right = rect.x + rect.width;
		const top = rect.y;
		const bottom = rect.y + rect.height;

		for (const p of path) {
			if (p.x >= left && p.x <= right && p.y >= top && p.y <= bottom) {
				return true;
			}
		}

		const rectLines = [
			{ p1: { x: left, y: top }, p2: { x: right, y: top } }, 
			{ p1: { x: right, y: top }, p2: { x: right, y: bottom } },
			{ p1: { x: right, y: bottom }, p2: { x: left, y: bottom } },
			{ p1: { x: left, y: bottom }, p2: { x: left, y: top } }
		];

		for (let i = 0; i < path.length; i++) {
			const p1 = path[i];
			const p2 = path[(i + 1) % path.length];
			for (const line of rectLines) {
				if (this.lineIntersectsLine(p1, p2, line.p1, line.p2)) {
					return true;
				}
			}
		}
		if (this.isPointInPolygon({x: left, y: top}, path)) {
			return true;
		}

		return false;
    }

    selectROI(isShift) {
        this._selectROIs = [];
        
        for (const it of this._rois) {
            it.pointsSelected = [];
        }
        
        for (const it of this._rois) {
            const before = it.select;
            const seled = this.testSelectROI(it);
            
            if (seled) {
                if (isShift) {
                    it.select = !before;
                } else {
                    it.select = true;
                }
            } else {
                it.select = false;
            }
            
            if (it.select) {
                this._selectROIs.push(it);
                // Support point selection for all multi-point ROIs (Polygon, Any, PolygonEdge, AnyEdge)
                if (before && it.isMorePoint() && !isShift) {
                    this.testSelectROIModify(it);
                }
            }
        }
        
        this._emitSelectIndexROIChange();
    }

    testSelectROIModify(src) {
        // src.points is already in image coordinates, no need to convert
        const roi = src.clone();
        src.pointsSelected = [];
        
        const size = roi.points.length;
        if (size < 2) return false;
        
        // Convert selection rect from window to image coordinates
        const selRect = this.windowToImageRect(this._drawTempRect);
        
        for (let i = 0; i < size; i++) {
            if (selRect.x <= roi.points[i].x &&
                roi.points[i].x <= selRect.x + selRect.width &&
                selRect.y <= roi.points[i].y &&
                roi.points[i].y <= selRect.y + selRect.height) {
                src.pointsSelected.push(i);
            }
        }
        
        return src.pointsSelected.length > 0;
    }

    clearSelectOtherROI(current) {
        for (const it of this._selectROIs) {
            if (it !== current) {
                it.select = false;
                it.pointsSelected = [];
            }
        }
        this._selectROIs = [current];
    }

    clearSelectROI() {
        this._selectROIs = [];
        for (const it of this._rois) {
            it.select = false;
            it.pointsSelected = [];
        }
    }

    selectROIByIndex(index) {
        if (index < 0 || index >= this._rois.length) return false;
        
        this.clearSelectROI();
        
        const roi = this._rois[index];
        roi.select = true;
        this._selectROIs.push(roi);
        
        this._emitSelectIndexROIChange();
        return true;
    }

    drawStart() {
        this._showMenu = false;
        this.startDrawROI(this._drawROI);
        
        const size = this._drawROI.points.length;
        let imgPos = { ...this._mouseDownPos };
        this.windowToImagePoint(imgPos);
        
        let lastPos = { ...this._lastMousePos };
        this.windowToImagePoint(lastPos);
        
        if (this._isEraseMode) {
            this._drawROI.points.push(imgPos);
            return;
        }
        
        const shape = this._drawShape;
        
        if (shape === MV.Constants.ShapeDraw.Any || shape === MV.Constants.ShapeDraw.AnyEdge ||
            shape === MV.Constants.ShapeDraw.Polygon || shape === MV.Constants.ShapeDraw.PolygonEdge) {
            this._drawROI.points.push(imgPos);
        } else if (shape === MV.Constants.ShapeDraw.HLine || shape === MV.Constants.ShapeDraw.VLine ||
                   shape === MV.Constants.ShapeDraw.Point) {
            this._drawROI.points = [imgPos];
        } else if (shape === MV.Constants.ShapeDraw.Rect1 || shape === MV.Constants.ShapeDraw.Line) {
            this._drawROI.points = [imgPos, imgPos];
        } else if (shape === MV.Constants.ShapeDraw.Rect2) {
            if (size === 2) {
                const ps1 = this._drawROI.points[0];
                const ps2 = this._drawROI.points[1];
                const distance = MV.CameraForm.distancePL(imgPos, ps1, ps2);
                const nc = this.calcNewCenter(imgPos, this._drawROI.rr.angle, ps1, ps2, this._drawROI.rr.center);
                this._drawROI.rr.center = nc;
                this._drawROI.rr.size.height = distance;
                this._drawROI.points.push(imgPos);
            } else if (size === 3) {
                const cs = this._drawROI.rr.center;
                this._drawROI.rr.angle = this.calcAngle(imgPos, cs);
                this._drawROI.points.push(imgPos);
            } else {
                if (size > 3) this._drawROI.points = [];
                this._drawROI.points.push(imgPos);
                this._drawROI.points.push(imgPos);
                this._drawROI.rr.center = { ...imgPos };
                this._drawROI.rr.angle = 0;
                this._drawROI.rr.size = { width: 1, height: 1 };
            }
        } else if (shape === MV.Constants.ShapeDraw.Ellipse || shape === MV.Constants.ShapeDraw.EllipseRing) {
            if (size === 1) {
                const cs = this._drawROI.rr.center;
                this._drawROI.rr.angle = this.calcAngle(imgPos, cs);
                this._drawROI.points.push(imgPos);
            } else {
                this._drawROI.rr.center = { ...imgPos };
                this._drawROI.rr.angle = 0;
                const sizeNew = this.calcTransformNewSize(imgPos, this._drawROI.rr);
                this._drawROI.rr.size = { width: Math.abs(sizeNew.x), height: Math.abs(sizeNew.y) };
                if (size > 1) this._drawROI.points = [];
                this._drawROI.points.push(imgPos);
            }
        } else if (shape === MV.Constants.ShapeDraw.Circle) {
            this._drawROI.rr.center = { ...imgPos };
            this._drawROI.rr.angle = 0;
            this._drawROI.rr.size = { width: 1, height: 1 };
            this._drawROI.points = [imgPos];
        } else if (shape === MV.Constants.ShapeDraw.Arc || shape === MV.Constants.ShapeDraw.CircleRing) {
            if (size === 1) {
                const center = this._drawROI.rr.center;
                let deg = this.calcAngle(imgPos, center);
                if (deg < 0) deg += 360;
                this._drawROI.re.startAngle = deg;
                this._drawROI.re.endAngle = 360;
                this._drawROI.points.push(imgPos);
            } else if (size === 2) {
                let degLast = this._drawROI.re.startAngle;
                const center = this._drawROI.rr.center;
                let deg = this.calcAngle(imgPos, center);
                if (deg < 0) deg += 360;
                if (deg <= degLast) deg += 360;
                this._drawROI.re.endAngle = deg;
                this._drawROI.points.push(imgPos);
            } else {
                this._drawROI.rr.center = { ...imgPos };
                this._drawROI.rr.angle = 0;
                this._drawROI.rr.size = { width: 1, height: 1 };
                this._drawROI.re.startAngle = 0;
                this._drawROI.re.endAngle = 360;
                if (size > 1) this._drawROI.points = [];
                this._drawROI.points.push(imgPos);
            }
        }
    }

    drawMove() {
        const size = this._drawROI.points.length;
        if (size === 0) return;
        
        let imgPos = { ...this._mouseMovePos };
        this.windowToImagePoint(imgPos);
        
        let lastPos = { ...this._lastMousePos };
        this.windowToImagePoint(lastPos);
        
        if (this._isEraseMode) {
            if (this._drawROI.points.length > 0) {
                this._drawROI.points[this._drawROI.points.length - 1] = imgPos;
            }
            return;
        }
        
        const shape = this._drawShape;
        
        if (shape === MV.Constants.ShapeDraw.Polygon || shape === MV.Constants.ShapeDraw.PolygonEdge) {
            if (this._drawROI.points.length > 0) {
                this._drawROI.points[this._drawROI.points.length - 1] = imgPos;
            }
        } else if (shape === MV.Constants.ShapeDraw.Any || shape === MV.Constants.ShapeDraw.AnyEdge) {
            this._drawROI.points.push(imgPos);
        } else if (shape === MV.Constants.ShapeDraw.HLine || shape === MV.Constants.ShapeDraw.VLine ||
                   shape === MV.Constants.ShapeDraw.Point) {
            this._drawROI.points = [imgPos];
        } else if (shape === MV.Constants.ShapeDraw.Rect1 || shape === MV.Constants.ShapeDraw.Line) {
            if (this._drawROI.points.length > 0) {
                this._drawROI.points[this._drawROI.points.length - 1] = imgPos;
            }
        } else if (shape === MV.Constants.ShapeDraw.Rect2) {
            if (size === 2) {
                this._drawROI.points[1] = imgPos;
                const ps1 = this._drawROI.points[0];
                const distance = MV.CameraForm.distancePP(imgPos, ps1);
                this._drawROI.rr.size.width = distance;
                this._drawROI.rr.angle = this.calcAngle(imgPos, ps1);
                this._drawROI.rr.center = { x: (ps1.x + imgPos.x) / 2, y: (ps1.y + imgPos.y) / 2 };
            } else if (size === 3) {
                const ps1 = this._drawROI.points[0];
                const ps2 = this._drawROI.points[1];
                const distance = MV.CameraForm.distancePL(imgPos, ps1, ps2);
                const nc = this.calcNewCenter(imgPos, this._drawROI.rr.angle, ps1, ps2, this._drawROI.rr.center);
                this._drawROI.rr.center = nc;
                this._drawROI.rr.size.height = distance;
            } else if (size === 4) {
                const cs = this._drawROI.rr.center;
                this._drawROI.rr.angle = this.calcAngle(imgPos, cs);
            }
        } else if (shape === MV.Constants.ShapeDraw.Ellipse || shape === MV.Constants.ShapeDraw.EllipseRing) {
            if (size === 1) {
                const sizeNew = this.calcTransformNewSize(imgPos, this._drawROI.rr);
                this._drawROI.rr.size = { width: Math.abs(sizeNew.x), height: Math.abs(sizeNew.y) };
            } else if (size === 2) {
                const cs = this._drawROI.rr.center;
                this._drawROI.rr.angle = this.calcAngle(imgPos, cs);
            }
        } else if (shape === MV.Constants.ShapeDraw.Circle) {
            const cs = this._drawROI.rr.center;
            const dxy = MV.CameraForm.distancePP(imgPos, cs);
            this._drawROI.rr.size = { width: dxy * 2, height: dxy * 2 };
        } else if (shape === MV.Constants.ShapeDraw.Arc || shape === MV.Constants.ShapeDraw.CircleRing) {
            if (size === 1) {
                const center = this._drawROI.rr.center;
                const dxy = MV.CameraForm.distancePP(imgPos, center);
                this._drawROI.rr.size = { width: dxy * 2, height: dxy * 2 };
            } else if (size === 2) {
                const center = this._drawROI.rr.center;
                let deg = this.calcAngle(imgPos, center);
                if (deg < 0) deg += 360;
                this._drawROI.re.startAngle = deg;
                this._drawROI.re.endAngle = 360;
            } else if (size === 3) {
                let degLast = this._drawROI.re.startAngle;
                const center = this._drawROI.rr.center;
                let deg = this.calcAngle(imgPos, center);
                if (deg < 0) deg += 360;
                if (deg <= degLast) deg += 360;
                this._drawROI.re.endAngle = deg;
            }
        }
    }

    drawEnd() {
        this._canvas.style.cursor = 'default';
        this._drawState = MV.Constants.DrawState.None;
        this._drawROI.genRotate();
        
        if (this._isEraseMode) {
            this.testCrossROI();
        } else {
            if (this._drawROI.empty()) {
                this._showMenu = false;
                this.resetROI(this._drawROI);
                this.__drawROI(this._drawShape);
                return;
            }
            this.addROI(this._drawROI);
        }
        
        this.resetROI(this._drawROI);
        this._showMenu = false;
        this.selectLastAddROI(1);
        this._emitDrawROIEnd(this._selectROIs.length > 0 ? this._selectROIs[0] : null);
        this._emitSelectIndexROIChange();
        this._emitChangedROI();
        this.__drawROI(this._drawShape);
    }

    endDraw() {
        this._canvas.style.cursor = 'default';
        this._drawState = MV.Constants.DrawState.None;
        this.resetROI(this._drawROI);
        this._showMenu = true;
        this._isEraseMode = false;
    }

    modifyStart() {
        this._drawState = MV.Constants.DrawState.Modify;
        this._canvas.style.cursor = 'pointer';
    }

    modifyEnd() {
        this._canvas.style.cursor = 'default';
        this._drawState = MV.Constants.DrawState.None;
        if (this._lastModifyROI) {
            this._lastModifyROI.modifyIndex = -1;
            this._lastModifyROI = null;
        }
    }

    modifyMove() {
        if (!this._lastModifyROI) return;
        
        const mps = this._lastModifyROI.modifyPoints;
        const mindex = this._lastModifyROI.modifyIndex;
        
        if (mindex > mps.length - 1 || mindex < 0) return;
        
        switch (mps[mindex].flag) {
            case MV.Constants.ModifyFlag.MoveCenter:
                this.moveModifyCenter();
                break;
            case MV.Constants.ModifyFlag.MovePoint:
                this.moveModifyPoint();
                break;
            case MV.Constants.ModifyFlag.Scale:
                this.moveModifyScale();
                break;
            case MV.Constants.ModifyFlag.Angle:
                this.moveModifyAngle();
                break;
        }
        
        this._emitChangedROI();
        this._emitSelectIndexROIChange();
    }

    moveModifyCenter() {
        const delta = this.calcMoveDelta();
        
        const shape = this._lastModifyROI.shape;
        
        if (shape === MV.Constants.ShapeDraw.Point || shape === MV.Constants.ShapeDraw.HLine ||
            shape === MV.Constants.ShapeDraw.VLine || shape === MV.Constants.ShapeDraw.Line ||
            shape === MV.Constants.ShapeDraw.Rect1 || shape === MV.Constants.ShapeDraw.Any ||
            shape === MV.Constants.ShapeDraw.AnyEdge || shape === MV.Constants.ShapeDraw.Polygon ||
            shape === MV.Constants.ShapeDraw.PolygonEdge) {
            
            for (const p of this._lastModifyROI.points) {
                p.x += delta.x;
                p.y += delta.y;
            }
            this._lastModifyROI.rr.center.x += delta.x;
            this._lastModifyROI.rr.center.y += delta.y;
        } else if (shape === MV.Constants.ShapeDraw.Circle || shape === MV.Constants.ShapeDraw.Rect2 ||
                   shape === MV.Constants.ShapeDraw.Ellipse || shape === MV.Constants.ShapeDraw.Arc ||
                   shape === MV.Constants.ShapeDraw.CircleRing || shape === MV.Constants.ShapeDraw.EllipseRing) {
            
            this._lastModifyROI.rr.center.x += delta.x;
            this._lastModifyROI.rr.center.y += delta.y;
        }
        
        for (const h of this._lastModifyROI.holes) {
            for (const p of h) {
                p.x += delta.x;
                p.y += delta.y;
            }
        }
        
        this._emitChangeImage();
    }

    moveModifyPoint() {
        let imgPos = { ...this._mouseMovePos };
        this.windowToImagePoint(imgPos);
        
        const shape = this._lastModifyROI.shape;
        
        switch (shape) {
            case MV.Constants.ShapeDraw.Any:
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.Polygon:
            case MV.Constants.ShapeDraw.PolygonEdge:
                {
                    // Check if there are selected points
                    if (this._lastModifyROI.pointsSelected.length === 0) {
                        // No selected points - move individual point
                        let idx = this._lastModifyROI.modifyIndex - 10;
                        // If rr.size is empty or Alt is not pressed, use standard index
                        const isSizeEmpty = !this._lastModifyROI.rr.size.width || !this._lastModifyROI.rr.size.height;
                        if (isSizeEmpty || !this._isAltDown) {
                            idx = this._lastModifyROI.modifyIndex - 1;
                        }
                        if (idx >= 0 && idx < this._lastModifyROI.points.length) {
                            this._lastModifyROI.points[idx] = { ...imgPos };
                            this._lastModifyROI.genRotate(true);
                        }
                    } else {
                        // There are selected points - move all selected points together
                        const delta = this.calcMoveDelta();
                        for (const mp of this._lastModifyROI.modifyPoints) {
                            mp.point.x += delta.x;
                            mp.point.y += delta.y;
                            const idx = mp.idx;
                            if (idx >= 0 && idx < this._lastModifyROI.points.length) {
                                this._lastModifyROI.points[idx].x += delta.x;
                                this._lastModifyROI.points[idx].y += delta.y;
                            }
                        }
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.Line:
                {
                    const idx = this._lastModifyROI.modifyIndex - 1;
                    if (idx >= 0 && idx < this._lastModifyROI.points.length) {
                        this._lastModifyROI.points[idx] = imgPos;
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.Rect1:
                {
                    const idx = this._lastModifyROI.modifyIndex - 1;
                    const rect = MV.Constants.Utils.getRectByPoints(this._lastModifyROI.points[0], this._lastModifyROI.points[1]);
                    
                    let newRect = { ...rect };
                    switch (idx) {
                        case 0:
                            newRect.width = rect.right - imgPos.x;
                            newRect.height = rect.bottom - imgPos.y;
                            newRect.x = imgPos.x;
                            newRect.y = imgPos.y;
                            break;
                        case 1:
                            newRect.width = imgPos.x - rect.left;
                            newRect.height = rect.bottom - imgPos.y;
                            newRect.y = imgPos.y;
                            break;
                        case 2:
                            newRect.width = imgPos.x - rect.left;
                            newRect.height = imgPos.y - rect.top;
                            break;
                        case 3:
                            newRect.width = rect.right - imgPos.x;
                            newRect.height = imgPos.y - rect.top;
                            newRect.x = imgPos.x;
                            break;
                    }
                    
                    this._lastModifyROI.points[0] = { x: newRect.x, y: newRect.y };
                    this._lastModifyROI.points[1] = { x: newRect.x + newRect.width, y: newRect.y + newRect.height };
                    this._lastModifyROI.genRotate(true);
                }
                break;
        }
        
        this._emitChangeImage();
    }

    moveModifyScale() {
        let imgPos = { ...this._mouseMovePos };
        this.windowToImagePoint(imgPos);
        
        const pd = this._lastModifyROI.rr.center;
        const shape = this._lastModifyROI.shape;
        
        // 对于多边形类型，保存旧的旋转矩形状态用于变换
        let oldRR = null;
        const isPolygonType = shape === MV.Constants.ShapeDraw.Any ||
                              shape === MV.Constants.ShapeDraw.AnyEdge ||
                              shape === MV.Constants.ShapeDraw.Polygon ||
                              shape === MV.Constants.ShapeDraw.PolygonEdge;
        
        if (isPolygonType && this._lastModifyROI.rr.size.width > 0) {
            oldRR = {
                center: { ...this._lastModifyROI.rr.center },
                size: { ...this._lastModifyROI.rr.size },
                angle: this._lastModifyROI.rr.angle
            };
        }
        
        switch (shape) {
            case MV.Constants.ShapeDraw.Rect2:
                {
                    const c = this.calcNewCenterModify(imgPos, this._lastModifyROI);
                    if (c.x !== 0 && c.y !== 0) {
                        this._lastModifyROI.rr.center = {x: c.x, y: c.y};
                        this._lastModifyROI.rr.size = { width: c.w, height: c.h };
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.Ellipse:
            case MV.Constants.ShapeDraw.EllipseRing:
                {
                    const helper = MV.TransformHelper.genTransform(this._lastModifyROI.rr.center, { width: 0, height: 0 }, this._lastModifyROI.rr.angle, true);
                    const newSize = helper.mapPoint(imgPos);
                    newSize.x = Math.abs(newSize.x) * 2;
                    newSize.y = Math.abs(newSize.y) * 2;
                    
                    const midx = this._lastModifyROI.modifyIndex;
                    if (midx === 2 || midx === 3) {
                        this._lastModifyROI.rr.size.width = newSize.x;
                    } else {
                        this._lastModifyROI.rr.size.height = newSize.y;
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.Circle:
            case MV.Constants.ShapeDraw.CircleRing:
                {
                    const dxy = MV.CameraForm.distancePP(imgPos, pd);
                    this._lastModifyROI.rr.size = { width: dxy * 2, height: dxy * 2 };
                }
                break;
                
            case MV.Constants.ShapeDraw.Any:
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.Polygon:
            case MV.Constants.ShapeDraw.PolygonEdge:
                {
                    const helper = MV.TransformHelper.genTransform(this._lastModifyROI.rr.center, { width: 0, height: 0 }, this._lastModifyROI.rr.angle, true);
                    const newSize = helper.mapPoint(imgPos);
                    newSize.x = Math.abs(newSize.x) * 2;
                    newSize.y = Math.abs(newSize.y) * 2;
                    
                    const midx = this._lastModifyROI.modifyIndex;
                    if (midx === 4 || midx === 5) {
                        this._lastModifyROI.rr.size.width = newSize.x;
                    } else if (midx === 2 || midx === 7) {
                        this._lastModifyROI.rr.size.height = newSize.y;
                    } else {
                        this._lastModifyROI.rr.size = { width: newSize.x, height: newSize.y };
                    }
                    
                    // 变换多边形的点以匹配新的旋转矩形
                    if (oldRR && this._lastModifyROI.rr.size.width > 0 && this._lastModifyROI.rr.size.height > 0) {
                        this._transformPolygonPoints(oldRR, this._lastModifyROI.rr);
                    }
                }
                break;
        }
        
        this._emitChangeImage();
    }
    
    /**
     * 根据旋转矩形的变化变换多边形的点
     * @param {Object} oldRR - 旧的旋转矩形 { center, size, angle }
     * @param {Object} newRR - 新的旋转矩形 { center, size, angle }
     */
    _transformPolygonPoints(oldRR, newRR) {
        if (!this._lastModifyROI || !this._lastModifyROI.points) return;
        
        const oldW = oldRR.size.width;
        const oldH = oldRR.size.height;
        const newW = newRR.size.width;
        const newH = newRR.size.height;
        
        if (oldW <= 0 || oldH <= 0 || newW <= 0 || newH <= 0) return;
        
        // 计算缩放比例
        const scaleX = newW / oldW;
        const scaleY = newH / oldH;
        
        // 构建变换：将点从旧旋转矩形坐标系变换到新旋转矩形坐标系
        // 变换顺序：平移到旧中心 -> 反向旋转旧角度 -> 缩放 -> 旋转新角度 -> 平移到新中心
        const transform = new MV.TransformHelper();
        transform.translate(newRR.center.x, newRR.center.y);
        transform.rotate(newRR.angle);
        transform.scale(scaleX, scaleY);
        transform.rotate(-oldRR.angle);
        transform.translate(-oldRR.center.x, -oldRR.center.y);
        
        // 应用变换到所有点
        for (let i = 0; i < this._lastModifyROI.points.length; i++) {
            const p = this._lastModifyROI.points[i];
            const transformed = transform.mapPoint(p);
            this._lastModifyROI.points[i] = transformed;
        }
    }

    moveModifyAngle() {
        let imgPos = { ...this._mouseMovePos };
        this.windowToImagePoint(imgPos);
        
        const mindex = this._lastModifyROI.modifyIndex;
        const shape = this._lastModifyROI.shape;
        
        const cs = this._lastModifyROI.rr.center;
        
        // 对于多边形类型，保存旧的角度用于变换
        let oldAngle = null;
        const isPolygonType = shape === MV.Constants.ShapeDraw.Any ||
                              shape === MV.Constants.ShapeDraw.AnyEdge ||
                              shape === MV.Constants.ShapeDraw.Polygon ||
                              shape === MV.Constants.ShapeDraw.PolygonEdge;
        
        if (isPolygonType && this._lastModifyROI.rr.size.width > 0) {
            oldAngle = this._lastModifyROI.rr.angle;
        }
        
        switch (shape) {
            case MV.Constants.ShapeDraw.Rect2:
            case MV.Constants.ShapeDraw.Ellipse:
                this._lastModifyROI.rr.angle = this.calcAngle(imgPos, cs);
                break;
                
            case MV.Constants.ShapeDraw.Any:
            case MV.Constants.ShapeDraw.AnyEdge:
            case MV.Constants.ShapeDraw.Polygon:
            case MV.Constants.ShapeDraw.PolygonEdge:
                this._lastModifyROI.rr.angle = this.calcAngle(imgPos, cs);
                
                // 变换多边形的点以匹配新的旋转角度
                if (oldAngle !== null && this._lastModifyROI.points.length > 0) {
                    const deltaAngle = this._lastModifyROI.rr.angle - oldAngle;
                    const center = this._lastModifyROI.rr.center;
                    
                    // 围绕旋转矩形中心旋转多边形的点
                    const transform = new MV.TransformHelper();
                    transform.translate(center.x, center.y);
                    transform.rotate(deltaAngle);
                    transform.translate(-center.x, -center.y);
                    
                    for (let i = 0; i < this._lastModifyROI.points.length; i++) {
                        const p = this._lastModifyROI.points[i];
                        const transformed = transform.mapPoint(p);
                        this._lastModifyROI.points[i] = transformed;
                    }
                }
                break;
                
            case MV.Constants.ShapeDraw.CircleRing:
            case MV.Constants.ShapeDraw.Arc:
                // 索引1: 起始角度, 索引2: 结束角度
                {
                    const newAngle = this.calcAngle(imgPos, cs);
                    if (mindex === 1) {
                        this._lastModifyROI.re.startAngle = newAngle;
                    } else if (mindex === 2) {
                        this._lastModifyROI.re.endAngle = newAngle;
                    }
                    // 重新计算控制点位置
                    this.getROIModifyPoints(this._lastModifyROI);
                }
                break;
                
            case MV.Constants.ShapeDraw.EllipseRing:
                // 索引5: 椭圆旋转角度, 索引6: 起始角度, 索引7: 结束角度
                {
                    if (mindex === 5) {
                        // 椭圆整体旋转角度
                        this._lastModifyROI.rr.angle = this.calcAngle(imgPos, cs);
                    } else if (mindex === 6) {
                        // 起始角度（需要考虑椭圆旋转）
                        const newAngle = this.calcAngle(imgPos, cs) - this._lastModifyROI.rr.angle;
                        this._lastModifyROI.re.startAngle = newAngle;
                    } else if (mindex === 7) {
                        // 结束角度（需要考虑椭圆旋转）
                        const newAngle = this.calcAngle(imgPos, cs) - this._lastModifyROI.rr.angle;
                        this._lastModifyROI.re.endAngle = newAngle;
                    }
                    // 重新计算控制点位置
                    this.getROIModifyPoints(this._lastModifyROI);
                }
                break;
        }
        
        this._emitChangeImage();
    }

    calcAngle(p1, p2) {
        let dx = p1.x - p2.x;
        if (dx === 0.0) dx = 0.000001;
        const dy = p1.y - p2.y;
        const a = Math.atan2(dy, dx);
        return MV.CameraForm.getDeg(a);
    }

    calcMoveDelta() {
        let imgPos = { ...this._mouseMovePos };
        this.windowToImagePoint(imgPos);
        
        let lastPos = { ...this._lastMousePos };
        this.windowToImagePoint(lastPos);
        
        return { x: imgPos.x - lastPos.x, y: imgPos.y - lastPos.y };
    }

    calcNewCenterModify(pos, rr) {
        const ps = this.getRect2ModifyImage(rr);    
        let c = { x: 0, y: 0, w: 0, h: 0 };
        let w = 0;
		let h = 0;
        if (rr.modifyIndex === 1) {
			w = MV.CameraForm.distancePL(pos, ps[3], ps[8]);
            h = MV.CameraForm.distancePL(pos, ps[6], ps[8]);
            c = { x: (ps[8].x + pos.x) / 2, y: (ps[8].y + pos.y) / 2, w: w, h: h };
        } else if (rr.modifyIndex === 8) {
			w = MV.CameraForm.distancePL(pos, ps[1], ps[6]);
            h = MV.CameraForm.distancePL(pos, ps[1], ps[3]);
            c = { x: (ps[1].x + pos.x) / 2, y: (ps[1].y + pos.y) / 2, w: w, h: h  };
        } else if (rr.modifyIndex === 3) {
			w = MV.CameraForm.distancePL(pos, ps[1], ps[6]);
            h = MV.CameraForm.distancePL(pos, ps[6], ps[8]);
            c = { x: (ps[6].x + pos.x) / 2, y: (ps[6].y + pos.y) / 2, w: w, h: h  };
        } else if (rr.modifyIndex === 6) {
			w = MV.CameraForm.distancePL(pos, ps[3], ps[8]);
            h = MV.CameraForm.distancePL(pos, ps[1], ps[3]);
            c = { x: (ps[3].x + pos.x) / 2, y: (ps[3].y + pos.y) / 2 , w: w, h: h };
        } else if (rr.modifyIndex === 4) {
			w = MV.CameraForm.distancePL(pos, ps[3], ps[8]);
            h = rr.rr.size.height;
            c = this.calcNewCenter(pos, rr.rr.angle + 90, ps[3], ps[8], rr.rr.center);
			c.w = w;
			c.h = h;
        } else if (rr.modifyIndex === 5) {
			w = MV.CameraForm.distancePL(pos, ps[1], ps[6]);
            h = rr.rr.size.height;
            c = this.calcNewCenter(pos, rr.rr.angle + 90, ps[1], ps[6], rr.rr.center);    
			c.w = w;
			c.h = h;
        } else if (rr.modifyIndex === 2) {
			w = rr.rr.size.width;
            h = MV.CameraForm.distancePL(pos, ps[6], ps[8]);
            c = this.calcNewCenter(pos, rr.rr.angle, ps[6], ps[8], rr.rr.center);
			c.w = w;
			c.h = h;
        } else if (rr.modifyIndex === 7) {
			w = rr.rr.size.width;
            h = MV.CameraForm.distancePL(pos, ps[1], ps[3]);
            c = this.calcNewCenter(pos, rr.rr.angle, ps[1], ps[3], rr.rr.center);
			c.w = w;
			c.h = h;
        }
        return c;
    }

    calcTransformNewSize(src, rr) {
        const cs = rr.center;
        return { x: Math.abs((src.x - cs.x) * 2), y: Math.abs((src.y - cs.y) * 2) };
    }

    moveImageStart() {
        this._mouseImageMovePos = { ...this._mouseDownPos };
        this.windowToImagePoint(this._mouseImageMovePos);
    }

    moveImageImpl() {
        let mp = { ...this._mouseMovePos };
        this.windowToImagePoint(mp);
        
        const deltap = { x: mp.x - this._mouseImageMovePos.x, y: mp.y - this._mouseImageMovePos.y };
        
        this._imagePart.x -= deltap.x;
        this._imagePart.y -= deltap.y;
        
        this._emitImagePartChanged();
    }

    moveImageEnd() {
        this._canvas.style.cursor = 'default';
        this._mouseImageMovePos = { x: 0, y: 0 };
        this._drawState = MV.Constants.DrawState.None;
    }

    moveROIImpl() {
        const distance = {
            x: this._mouseMovePos.x - this._lastMousePos.x,
            y: this._mouseMovePos.y - this._lastMousePos.y
        };
        
        let size = { width: distance.x, height: distance.y };
        this.windowToImageSize(size);
        
        this.moveROI(size.width, size.height);
    }

    moveROI(x, y) {
        for (const it of this._selectROIs) {
            const shape = it.shape;
            
            if (shape === MV.Constants.ShapeDraw.Any || shape === MV.Constants.ShapeDraw.AnyEdge ||
                shape === MV.Constants.ShapeDraw.Polygon || shape === MV.Constants.ShapeDraw.PointsEdge ||
                shape === MV.Constants.ShapeDraw.PolygonEdge || shape === MV.Constants.ShapeDraw.Point ||
                shape === MV.Constants.ShapeDraw.HLine || shape === MV.Constants.ShapeDraw.VLine ||
                shape === MV.Constants.ShapeDraw.Line || shape === MV.Constants.ShapeDraw.Rect1) {
                
                for (const p of it.points) {
                    p.x += x;
                    p.y += y;
                }
            } else if (shape === MV.Constants.ShapeDraw.Circle || shape === MV.Constants.ShapeDraw.Rect2 ||
                       shape === MV.Constants.ShapeDraw.Ellipse || shape === MV.Constants.ShapeDraw.Arc ||
                       shape === MV.Constants.ShapeDraw.EllipseRing || shape === MV.Constants.ShapeDraw.CircleRing) {
                
                it.rr.center.x += x;
                it.rr.center.y += y;
            }
            
            if (shape !== MV.Constants.ShapeDraw.RegionEdge) {
                for (const h of it.holes) {
                    for (const p of h) {
                        p.x += x;
                        p.y += y;
                    }
                }
            }
        }
        
        this._emitChangedROI();
        this.update();
    }

    zoomImage(scale, cur) {
        let curPos = { ...cur };
        this.windowToImagePoint(curPos);
        
        const rec = { ...this._imagePart };
        const col = rec.width;
        const row = rec.height;
        
        const percentC = (curPos.x - rec.x) / col;
        const percentR = (curPos.y - rec.y) / row;
        
        const isCantZoom = row < 3 || col < 3;
        if (isCantZoom) {
            if (scale < 1) return;
            else scale = 5;
        }
        
        const newRow = row * scale;
        const newCol = col * scale;
        
        const x = curPos.x - newCol * percentC;
        const y = curPos.y - newRow * percentR;
        
        this._imagePart = { x, y, width: newCol, height: newRow };
        
        this._emitImagePartChanged();
        this.update();
    }

    zoomImageEnd() {
        if (!this._image) return;
        
        this._canvas.style.cursor = 'default';
        
        const rect = { ...this._drawTempRect };
        this.windowToImageRect(rect);
        
        const imagePart = { x: 0, y: 0, width: this._image.width, height: this._image.height };
        const scale = imagePart.height / imagePart.width;
        
        if (this._imageMode === MV.Constants.ImageMode.FitToWidth) {
            rect.height = rect.width * scale;
        } else if (this._imageMode === MV.Constants.ImageMode.FitToHeight) {
            rect.width = rect.height / scale;
        } else if (this._imageMode === MV.Constants.ImageMode.FitRatioAuto) {
            const scaleRect = rect.height / rect.width;
            if (scaleRect < scale) {
                rect.height = rect.width * scale;
            } else {
                rect.width = rect.height / scale;
            }
        }
        
        this._imagePart = rect;
        this._drawTempRect = { x: 0, y: 0, width: 0, height: 0 };
        
        this._canvas.style.cursor = 'default';
        this._drawState = MV.Constants.DrawState.None;
    }

    startDrawROI(roi) {
        roi.visible = true;
        roi.shape = this._drawShape;
        roi.color = { ...this._drawColor };
        roi.label = this._drawLabel;
        roi.arrowSize = this._drawArrowSize;
        roi.eraseWidth = this._drawShape === MV.Constants.ShapeDraw.PolygonEdge ? this._eraseWidth : 0;
        roi.edgeLineWidth = this._drawEdgeWidth;
    }

    resetROI(roi) {
        roi.modifyIndex = -1;
        roi.visible = false;
        roi.points = [];
        roi.modifyPoints = [];
        roi.rr = new MV.ROIData.RotateROI();
        roi.color = { r: 0, g: 255, b: 0, a: 128 };
        roi.index = -1;
        roi.shape = MV.Constants.ShapeDraw.Rect2;
        roi.select = false;
        roi.re = new MV.ROIData.RotateROIExtend(360, 0, 0);
        roi.clearHoles();
        roi.eraseWidth = 0;
        roi.edgeLineWidth = 0;
    }

    addROI(roi) {
        const add = roi.clone();
        add.index = this._rois.length;
        this._rois.push(add);
        this._emitChangedROI();
    }

    removeROI(index) {
        if (index > this._rois.length - 1 || index < 0) return;
        
        const address = this._rois[index];
        if (address.select) {
            this._selectROIs = this._selectROIs.filter(r => r !== address);
        }
        
        this._rois.splice(index, 1);
        
        for (let i = index; i < this._rois.length; i++) {
            this._rois[i].index = i;
        }
        
        this._emitChangedROI();
        this._emitSelectIndexROIChange();
    }

    deleteROI() {
        for (let i = this._rois.length - 1; i >= 0; i--) {
            if (this._rois[i].select) {
                this._selectROIs = this._selectROIs.filter(r => r !== this._rois[i]);
                this._rois.splice(i, 1);
            }
        }
        
        for (let i = 0; i < this._rois.length; i++) {
            this._rois[i].index = i;
        }
        
        this._emitChangedROI();
        this._emitSelectIndexROIChange();
        this.update();
    }

    resetEraseROI() {
        for (const it of this._rois) {
            if (it.select) {
                it.clearHoles();
            }
        }
        this._emitChangedROI();
        this.update();
    }

    clearROI(update = true) {
        this._rois = [];
        this._selectROIs = [];
        this.resetROI(this._drawROI);
        this._lastModifyROI = null;
        
        if (update) {
            this._emitChangedROI();
            this._emitSelectIndexROIChange();
        }
    }

    clear(update = true) {
        this.clearROI(update);
        this.clearObject();
    }

    setROI(index, roi) {
        if (index > this._rois.length - 1 || index < 0) return;
        this._rois[index] = roi.clone();
        this._emitChangedROI();
    }

    getROI(index) {
        if (index > this._rois.length - 1 || index < 0) {
            const roi = new MV.ROIData.DrawROI();
            roi.visible = false;
            return roi;
        }
        return this._rois[index].clone();
    }

    getROIPtr(index) {
        if (index > this._rois.length - 1 || index < 0) return null;
        return this._rois[index];
    }

    getROICount() {
        return this._rois.length;
    }

    getSelectROI(index) {
        if (index > this._selectROIs.length - 1 || index < 0) return null;
        return this._selectROIs[index];
    }

    getSelectROICount() {
        return this._selectROIs.length;
    }

    selectLastAddROI(size) {
        this.clearSelectROI();
        
        const roiSize = this._rois.length;
        const d = roiSize - size;
        
        if (d < 0) return;
        
        for (let i = d; i < roiSize; i++) {
            const roi = this._rois[i];
            roi.select = true;
            this._selectROIs.push(roi);
        }
        
        this._emitSelectIndexROIChange();
    }

    copyROI() {
        const size = this._selectROIs.length;
        
        for (const it of this._selectROIs) {
            this.addROI(it);
        }
        
        this.selectLastAddROI(size);
        this._emitChangedROI();
        this._emitSelectIndexROIChange();
    }

    testCrossROI() {
        const ps = [...this._drawROI.points];
        
        for (const roi of this._rois) {
            if (!roi.isEdge()) {
                if (roi.isRotate()) {
                    if (roi.shape === MV.Constants.ShapeDraw.Rect2) {
                        const rect = this.getRect2ModifyImage(roi);
                        const one = [rect[1], rect[3], rect[8], rect[6]];
                        if (this.polygonIntersectsPolygon(ps, one)) {
                            roi.eraseWidth = this._drawROI.eraseWidth;
                            roi.addHole(ps);
                        }
                    } else if (roi.shape === MV.Constants.ShapeDraw.Circle) {
                        const brf = roi.rr.boundRect();
                        if (this.pointInEllipse(ps, brf.center, brf.width / 2, brf.height / 2)) {
                            roi.eraseWidth = this._drawROI.eraseWidth;
                            roi.addHole(ps);
                        }
                    } else if (roi.shape === MV.Constants.ShapeDraw.Ellipse) {
                        if (this.pointInEllipse(ps, roi.rr.center, roi.rr.size.width / 2, roi.rr.size.height / 2)) {
                            roi.eraseWidth = this._drawROI.eraseWidth;
                            roi.addHole(ps);
                        }
                    }
                } else {
                    if (roi.shape === MV.Constants.ShapeDraw.Rect1) {
                        const rect = MV.Constants.Utils.getRectByPoints(roi.points[0], roi.points[1]);
                        const p = [
                            { x: rect.left, y: rect.top },
                            { x: rect.right, y: rect.top },
                            { x: rect.right, y: rect.bottom },
                            { x: rect.left, y: rect.bottom },
                            { x: rect.left, y: rect.top }
                        ];
                        if (this.polygonIntersectsPolygon(ps, p)) {
                            roi.eraseWidth = this._drawROI.eraseWidth;
                            roi.addHole(ps);
                        }
                    } else {
                        if (this.polygonsIntersect(ps, roi.points)) {
                            roi.eraseWidth = this._drawROI.eraseWidth;
                            roi.addHole(ps);
                        }
                    }
                }
            } else if (roi.isPolyLine()) {
                if (roi.edgeLineWidth > 1) {
                    if (this.polygonIntersectsPolygon(ps, roi.points)) {
                        roi.eraseWidth = this._drawROI.eraseWidth;
                        roi.addHole(ps);
                    }
                }
            }
        }
    }

    polygonIntersectsPolygon(p1, p2) {
        for (const p of p1) {
            if (this.pointInPolygon(p, p2)) return true;
        }
        for (const p of p2) {
            if (this.pointInPolygon(p, p1)) return true;
        }
        return false;
    }

    polygonsIntersect(p1, p2) {
        return this.polygonIntersectsPolygon(p1, p2);
    }

    pointInPolygon(p, polygon) {
        let inside = false;
        for (let i = 0, j = polygon.length - 1; i < polygon.length; j = i++) {
            const xi = polygon[i].x, yi = polygon[i].y;
            const xj = polygon[j].x, yj = polygon[j].y;
            
            const intersect = ((yi > p.y) !== (yj > p.y)) &&
                (p.x < (xj - xi) * (p.y - yi) / (yj - yi) + xi);
            if (intersect) inside = !inside;
        }
        return inside;
    }

    pointInEllipse(points, center, rx, ry) {
        for (const p of points) {
            const dx = p.x - center.x;
            const dy = p.y - center.y;
            if ((dx * dx) / (rx * rx) + (dy * dy) / (ry * ry) <= 1) {
                return true;
            }
        }
        return false;
    }

    addObject(object) {
        const add = object.clone();
        add.visible = true;
        
        if (this._enableDisplay) {
            add.index = this._displayObjects.length;
            this._displayObjects.push(add);
        } else {
            add.index = this._objects.length;
            this._objects.push(add);
        }
    }

    clearObject() {
        this._objects = [];
        this._strings = [];
        this._displayObjects = [];
        this._displayStrings = [];
    }

    writeString(str, pos, color, font, windowFontSize = true, global = false) {
        const w = new MV.ROIData.DrawString(pos, color, font, str, windowFontSize, global);
        
        if (this._enableDisplay) {
            this._displayStrings.push(w);
        } else {
            this._strings.push(w);
        }
    }

    clearWindow() {
        this._strings = [];
        this._objects = [];
        this._displayStrings = [];
        this._displayObjects = [];
        this.update();
    }

    displayAOI(rect, color) {
        if (!rect.width || !rect.height) return;
        
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Rect1;
        
        const rectWindow = { x: 0, y: 0, width: this._image ? this._image.width : 0, height: this._image ? this._image.height : 0 };
        object.points = [
            { x: rectWindow.x, y: rectWindow.y },
            { x: rectWindow.x + rectWindow.width, y: rectWindow.y + rectWindow.height }
        ];
        object.color = color;
        object.eraseWidth = 0;
        
        const hole = [
            { x: rect.x, y: rect.y },
            { x: rect.x + rect.width, y: rect.y },
            { x: rect.x + rect.width, y: rect.y + rect.height },
            { x: rect.x, y: rect.y + rect.height },
            { x: rect.x, y: rect.y }
        ];
        object.addHole(hole);
        
        this.addObject(object);
    }

    displayRect1(rect) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Rect1;
        object.points = [
            { x: rect.x, y: rect.y },
            { x: rect.x + rect.width, y: rect.y + rect.height }
        ];
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayRect2(rect) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Rect2;
        object.rr = rect instanceof MV.ROIData.RotateROI ? rect.clone() : new MV.ROIData.RotateROI(rect.center, rect.size, rect.angle);
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayLine(start, end) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Line;
        object.points = [start, end];
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayHVLine(pos, isVLine) {
        const object = new MV.ROIData.DrawROI();
        object.shape = isVLine ? MV.Constants.ShapeDraw.VLine : MV.Constants.ShapeDraw.HLine;
        object.points = [pos];
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayCircle(circle) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Circle;
        object.rr = circle instanceof MV.ROIData.RotateROI ? circle.clone() : new MV.ROIData.RotateROI(circle.center, { width: circle.size.width, height: circle.size.width
 }, circle.angle);
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayEllipse(ellipse) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Ellipse;
        object.rr = ellipse instanceof MV.ROIData.RotateROI ? ellipse.clone() : new MV.ROIData.RotateROI(ellipse.center, ellipse.size, ellipse.angle);
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayPoints(polygon) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.PointsEdge;
        object.points = polygon;
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayPolygon(polygon) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Polygon;
        object.points = polygon;
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayPolygonEdge(polygon) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.PolygonEdge;
        object.points = polygon;
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayPoint(point) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.Point;
        object.points = [point];
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    displayRegion(polygon, holes) {
        const object = new MV.ROIData.DrawROI();
        object.shape = MV.Constants.ShapeDraw.RegionEdge;
        object.points = polygon;
        object.holes = holes;
        object.color = { ...this._drawColor };
        this.addObject(object);
    }

    disableDisplayObject() {
        this._enableDisplay = false;
    }

    enableDisplayObject() {
        this._enableDisplay = true;
        this._displayObjects = [...this._displayObjects, ...this._objects];
        this._displayStrings = [...this._displayStrings, ...this._strings];
        this._objects = [];
        this._strings = [];
    }

    setDisplayImage(image) {
        if (!image) return;
        
        this._image = image;
        this._imageElement = image;
        
        if (this._renderer) {
            this._renderer.setImage(image);
        }
        
        this._isResetImage = true;
        this._emitChangeImage();
    }

    setDisplayImageFromElement(imgElement) {
        if (!imgElement) return;
        
        this._imageElement = imgElement;
        this._image = {
            width: imgElement.width,
            height: imgElement.height
        };
        
        if (this._renderer) {
            this._renderer.setImage(imgElement);
        }
        
        this._isResetImage = true;
        this._emitChangeImage();
    }

    resetImage() {
        this._isResetImage = true;
        this.update();
    }

    zoomImageState() {
        this._drawState = MV.Constants.DrawState.Zoom;
        this._canvas.style.cursor = 'crosshair';
    }

    moveImage() {
        this._drawState = MV.Constants.DrawState.Move;
        this._canvas.style.cursor = 'grab';
    }

    measureLine() {
        this._drawState = MV.Constants.DrawState.Measure;
        this._canvas.style.cursor = 'crosshair';
    }
    drawROI(shape){
        this._isEraseMode = false;
        this.__drawROI(shape);
    }
    __drawROI(shape) {
        if (this._rois.length === 0 && this._isEraseMode) {
            this._isEraseMode = false;
            return;
        }
        
        const flag = this._getShapeDrawFlag(shape);
        if ((this._drawFlag & flag) === 0) return;
        
        this._drawShape = shape;
        this._drawState = MV.Constants.DrawState.Draw;
        this.restoreCursor();
    }

    _getShapeDrawFlag(shape) {
        switch (shape) {
            case MV.Constants.ShapeDraw.Point: return MV.Constants.ShapeDrawFlag.PointFlag;
            case MV.Constants.ShapeDraw.Line: return MV.Constants.ShapeDrawFlag.LineFlag;
            case MV.Constants.ShapeDraw.Rect1: return MV.Constants.ShapeDrawFlag.Rect1Flag;
            case MV.Constants.ShapeDraw.Rect2: return MV.Constants.ShapeDrawFlag.Rect2Flag;
            case MV.Constants.ShapeDraw.Circle: return MV.Constants.ShapeDrawFlag.CircleFlag;
            case MV.Constants.ShapeDraw.Ellipse: return MV.Constants.ShapeDrawFlag.EllipseFlag;
            case MV.Constants.ShapeDraw.Polygon: return MV.Constants.ShapeDrawFlag.PolygonFlag;
            case MV.Constants.ShapeDraw.PolygonEdge: return MV.Constants.ShapeDrawFlag.PolygonEdgeFlag;
            case MV.Constants.ShapeDraw.Any: return MV.Constants.ShapeDrawFlag.AnyFlag;
            case MV.Constants.ShapeDraw.AnyEdge: return MV.Constants.ShapeDrawFlag.AnyEdgeFlag;
            case MV.Constants.ShapeDraw.CircleRing: return MV.Constants.ShapeDrawFlag.CircleRingFlag;
            case MV.Constants.ShapeDraw.EllipseRing: return MV.Constants.ShapeDrawFlag.EllipseRingFlag;
            default: return 0;
        }
    }

    restoreCursor() {
        if (this._drawState === MV.Constants.DrawState.Draw || this._drawState === MV.Constants.DrawState.AIDraw) {
            if (!this._isEraseMode) {
                if (this._drawShape === MV.Constants.ShapeDraw.PolygonEdge ||
                    this._drawShape === MV.Constants.ShapeDraw.AnyEdge ||
                    this._drawShape === MV.Constants.ShapeDraw.Line ||
                    this._drawShape === MV.Constants.ShapeDraw.Point) {
                    this._canvas.style.cursor = 'crosshair';
                } else {
                    this._canvas.style.cursor = 'crosshair';
                }
            } else {
                if (this._drawShape === MV.Constants.ShapeDraw.PolygonEdge) {
                    this._canvas.style.cursor = 'crosshair';
                } else {
                    this._canvas.style.cursor = 'crosshair';
                }
            }
        }
    }

    setDrawColor(color) {
        this._drawColor = { ...color };
    }

    setDrawLabel(label) {
        this._drawLabel = label;
    }

    getDrawLabel() {
        return this._drawLabel;
    }

    setDrawFont(font) {
        this._drawFont = { ...font };
    }

    setDrawLineWidth(width) {
        this._drawLineWidth = width;
    }

    setEdgeWidth(width) {
        this._drawEdgeWidth = width;
    }

    setEraseWidth(width) {
        this._eraseWidth = width;
    }

    setDrawArrowSize(size) {
        this._drawArrowSize = size;
    }

    setDrawControlRectSize(size) {
        this._ctrlRectSize = size;
    }

    setImageMode(im) {
        this._imageMode = im;
    }

    setAlignMode(am) {
        this._alignMode = am;
    }

    setMoveDistance(distance) {
        this._distanceMove = distance;
    }

    setDrawCross(draw) {
        this._drawCross = draw;
    }

    setOnlyDisplay(onlyDisplay) {
        this._onlyDisplay = onlyDisplay;
        this.update();
    }

    setDisplayGrid(display) {
        this._displayGrid = display;
    }

    setDisplayArrow(display) {
        this._displayArrow = display;
    }

    setBlendMode(isBlend) {
        this._blendMode = isBlend;
    }

    setDisplayMode(isFull) {
        this._isFill = isFull;
    }

    setCanFullScreen(canFull) {
        this._canFullScreen = canFull;
    }

    setFullScreenState(isFull, castFull = false, isFullAll = true) {
        this._emitFullScreenEvent(isFull);
    }

    setDrawShapeMask(drawFlag) {
        this._drawFlag = drawFlag;
    }

    getDrawROIJson() {
        const ja = [];
        for (const roi of this._rois) {
            if (roi.isValid()) {
                ja.push(roi.toJSON());
            }
        }
        return JSON.stringify(ja, null, 2);
    }

    setROIs(rois) {
        this.clearROI();
        
        const ros = rois.map(it => it.clone());
        this._rois = ros;
        
        this._emitChangedROI();
    }

    getROIs() {
        return this._rois.map(it => it.clone());
    }

    getWindow() {
        return { ...this._window };
    }

    getWindowPart() {
        return { ...this._windowPart };
    }

    getImagePart() {
        return { ...this._imagePart };
    }

    isDisplayObject() {
        return this._displayObject;
    }

    isDisplayROI() {
        return this._displayROI;
    }

    getDisplayMode() {
        return this._isFill;
    }

    canFullScreen() {
        return this._canFullScreen;
    }

    getDisplayColor() {
        return this._drawColor;
    }

    getDrawColor() {
        return { ...this._drawColor };
    }

    getDrawFont() {
        return { ...this._drawFont };
    }

    getDrawLineWidth() {
        return this._drawLineWidth;
    }

    getEraseWidth() {
        return this._eraseWidth;
    }

    getEdgeWidth() {
        return this._drawEdgeWidth;
    }

    getDrawArrowSize() {
        return this._drawArrowSize;
    }

    getControlRectSize() {
        return this._ctrlRectSize;
    }

    getImageMode() {
        return this._imageMode;
    }

    getAlignMode() {
        return this._alignMode;
    }

    getMoveDistance() {
        return this._distanceMove;
    }

    isOnlyDisplay() {
        return this._onlyDisplay;
    }

    setRGB(isRGB) {
    }

    isRGB() {
        return false;
    }

    setMeasureScale(scale) {
        this._measureScale = scale;
    }

    getMeasureScale() {
        return this._measureScale;
    }

    getDrawShapeMask() {
        return this._drawFlag;
    }

    isDrawCross() {
        return this._drawCross;
    }

    isDisplayGrid() {
        return this._displayGrid;
    }

    isDisplayArrow() {
        return this._displayArrow;
    }

    isBlendMode() {
        return this._blendMode;
    }

    getDisplayImage() {
        return this._imageElement;
    }

    getImageSize() {
        if (!this._image) return { w: 0, h: 0 };
        return { w: this._image.width, h: this._image.height };
    }

    on(event, callback) {
        if (this._callbacks[event]) {
            this._callbacks[event].push(callback);
        }
    }

    off(event, callback) {
        if (this._callbacks[event]) {
            this._callbacks[event] = this._callbacks[event].filter(cb => cb !== callback);
        }
    }

    _emitChangedROI() {
        for (const cb of this._callbacks.changedROI) {
            cb();
        }
    }

    _emitDrawROIEnd(roi) {
        for (const cb of this._callbacks.drawROIEnd) {
            cb(roi);
        }
    }

    _emitGetTempRect(rect) {
        for (const cb of this._callbacks.getTempRect) {
            cb(rect);
        }
    }

    _emitSelectIndexROIChange() {
        for (const cb of this._callbacks.selectROIIndexChanged) {
            cb(this._selectROIs.length > 0 ? this._selectROIs[0] : null);
        }
    }

    _emitGetDisplayInfo(info) {
        for (const cb of this._callbacks.getDisplayInfo) {
            cb(info);
        }
    }

    _emitDoneEvent() {
        for (const cb of this._callbacks.doneEvent) {
            cb();
        }
    }

    _emitRegEvent() {
        for (const cb of this._callbacks.regEvent) {
            cb();
        }
    }

    _emitFullScreenEvent(isFull) {
        for (const cb of this._callbacks.fullScreenEvent) {
            cb(isFull);
        }
    }

    _emitChangeOnlyDisplay() {
        for (const cb of this._callbacks.changeOnlyDisplay) {
            cb();
        }
    }

    _emitImagePartChanged() {
        for (const cb of this._callbacks.imagePartChanged) {
            cb(this._imagePart);
        }
    }

    _emitBrowse(next) {
        for (const cb of this._callbacks.browse) {
            cb(next);
        }
    }

    _emitChangeImage() {
        for (const cb of this._callbacks.changeImage) {
            cb();
        }
    }

    _emitContextMenu(x, y) {
        // Trigger context menu via custom event on canvas
        const event = new CustomEvent('mvcontextmenu', { detail: { x, y } });
        this._canvas.dispatchEvent(event);
    }

    setShowMenu(show) {
        this._showMenu = show;
    }

    getShowMenu() {
        return this._showMenu;
    }

    setEraseMode(isErase) {
        this._isEraseMode = isErase;
    }

    isEraseMode() {
        return this._isEraseMode;
    }

    getDrawState() {
        return this._drawState;
    }

    getDrawShape() {
        return this._drawShape;
    }

    getDrawROI() {
        return this._drawROI;
    }

    setDisplayObject(display) {
        this._displayObject = display;
    }

    setDisplayROI(display) {
        this._displayROI = display;
    }

    setDisplay(value1, value2) {
        this._displayROI = value1;
        this._displayObject = value2;
    }

    endDrawState() {
        this.endDraw();
    }

    deleteROIAction() {
        this.deleteROI();
    }

    moveROIAction() {
        this._drawState = MV.Constants.DrawState.StartMoveROI;
        this._canvas.style.cursor = 'move';
    }

    modifyROIAction() {
        this._drawState = MV.Constants.DrawState.StartModifyROI;
        this._canvas.style.cursor = 'pointer';
    }

    copyROIAction() {
        this.copyROI();
        this._drawState = MV.Constants.DrawState.StartMoveROI;
        this._canvas.style.cursor = 'move';
    }

    resetEraseROIAction() {
        this.resetEraseROI();
    }

    eraseAction() {
        this._isEraseMode = true;
        this.__drawROI(MV.Constants.ShapeDraw.PolygonEdge);
    }

    eraseRegionAction() {
        this._isEraseMode = true;
        this.__drawROI(MV.Constants.ShapeDraw.Polygon);
    }

    setCanDone(canDone) {
    }

    setCanReg(canReg) {
    }

    loadImage() {
        const input = document.createElement('input');
        input.type = 'file';
        input.accept = 'image/*,.yaml';
        
        input.onchange = (e) => {
            const file = e.target.files[0];
            if (!file) return;
            
            if (file.name.endsWith('.yaml')) {
                console.warn('YAML file loading not supported in browser');
                return;
            }
            
            const reader = new FileReader();
            reader.onload = (event) => {
                const img = new Image();
                img.onload = () => {
                    this.setDisplayImageFromElement(img);
                    this.update();
                };
                img.src = event.target.result;
            };
            reader.readAsDataURL(file);
        };
        
        input.click();
    }

    saveImage() {
        if (!this._canvas) return;
        
        const link = document.createElement('a');
        link.download = 'image.png';
        link.href = this._canvas.toDataURL('image/png');
        link.click();
    }

    saveDumpImage() {
        this.saveImage();
    }

    copyImage() {
        if (!this._canvas) return;
        
        this._canvas.toBlob((blob) => {
            const item = new ClipboardItem({ 'image/png': blob });
            navigator.clipboard.write([item]);
        });
    }

    pasteImage() {
        // 检查剪贴板 API 是否可用
        if (!navigator.clipboard || !navigator.clipboard.read) {
            console.error('Clipboard API not supported in this browser');
            alert('您的浏览器不支持剪贴板读取功能，请使用现代浏览器（如 Chrome、Edge、Firefox）');
            return;
        }

        // 尝试请求权限
        navigator.permissions.query({ name: 'clipboard-read' }).then((result) => {
            if (result.state === 'denied') {
                alert('剪贴板读取权限被拒绝，请在浏览器设置中允许访问剪贴板');
                return;
            }

            navigator.clipboard.read().then((items) => {
                let foundImage = false;
                for (const item of items) {
                    for (const type of item.types) {
                        if (type.startsWith('image/')) {
                            foundImage = true;
                            item.getType(type).then((blob) => {
                                const img = new Image();
                                img.onload = () => {
                                    // 释放之前的图片 URL
                                    if (this._lastImageURL && this._lastImageURL.startsWith('blob:')) {
                                        URL.revokeObjectURL(this._lastImageURL);
                                    }
                                    this._lastImageURL = img.src;
                                    this.setDisplayImageFromElement(img);
                                    this.resetImage();
                                };
                                img.onerror = () => {
                                    console.error('Failed to load image from clipboard');
                                    alert('无法加载剪贴板中的图片');
                                };
                                img.src = URL.createObjectURL(blob);
                            }).catch((err) => {
                                console.error('Failed to get blob from clipboard item:', err);
                            });
                        }
                    }
                }
                if (!foundImage) {
                    alert('剪贴板中没有找到图片，请先复制一张图片');
                }
            }).catch((err) => {
                console.error('Failed to read clipboard:', err);
                if (err.name === 'NotAllowedError') {
                    alert('没有权限读取剪贴板，请允许访问剪贴板');
                } else {
                    alert('读取剪贴板失败: ' + err.message);
                }
            });
        }).catch((err) => {
            // 某些浏览器不支持 permissions API，直接尝试读取
            navigator.clipboard.read().then((items) => {
                let foundImage = false;
                for (const item of items) {
                    for (const type of item.types) {
                        if (type.startsWith('image/')) {
                            foundImage = true;
                            item.getType(type).then((blob) => {
                                const img = new Image();
                                img.onload = () => {
                                    if (this._lastImageURL && this._lastImageURL.startsWith('blob:')) {
                                        URL.revokeObjectURL(this._lastImageURL);
                                    }
                                    this._lastImageURL = img.src;
                                    this.setDisplayImageFromElement(img);
                                    this.resetImage();
                                };
                                img.onerror = () => {
                                    console.error('Failed to load image from clipboard');
                                    alert('无法加载剪贴板中的图片');
                                };
                                img.src = URL.createObjectURL(blob);
                            });
                        }
                    }
                }
                if (!foundImage) {
                    alert('剪贴板中没有找到图片，请先复制一张图片');
                }
            }).catch((err) => {
                console.error('Failed to read clipboard:', err);
                alert('读取剪贴板失败: ' + err.message);
            });
        });
    }
};

window.MV = MV;
})(window);
