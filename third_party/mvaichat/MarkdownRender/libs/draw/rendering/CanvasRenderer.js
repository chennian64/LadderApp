(function(window) {
    'use strict';
    
    var MV = window.MV || {};
    window.MV = MV;

    MV.CanvasRenderer = class CanvasRenderer {
    constructor(canvas) {
        this._canvas = canvas;
        this._ctx = canvas ? canvas.getContext('2d', { willReadFrequently: true }) : null;
        this._image = null;
        this._imagePart = { x: 0, y: 0, width: 0, height: 0 };
        this._windowPart = { x: 0, y: 0, width: 0, height: 0 };
        this._window = { x: 0, y: 0, width: 0, height: 0 };
        this._displayGrid = false;
        this._tile = null;
        this._drawColor = { r: 0, g: 255, b: 0, a: 128 };
        this._drawLineWidth = 2;
        this._drawFont = { family: 'Arial', size: 14 };
        this._antialiasing = true;
        this._pixelated = true; // 像素化模式：放大时保持清晰锐利
        this._smoothingThreshold = 1.0; // 缩放阈值：低于此值时启用平滑
    }

    static create(canvas) {
        return new CanvasRenderer(canvas);
    }

    init() {
        if (this._canvas) {
            this._ctx = this._canvas.getContext('2d');
            this.createTile();
        }
        return this;
    }

    createTile() {
        const tileCanvas = document.createElement('canvas');
        tileCanvas.width = 16;
        tileCanvas.height = 16;
        const tileCtx = tileCanvas.getContext('2d');
        tileCtx.fillStyle = '#ffffff';
        tileCtx.fillRect(0, 0, 16, 16);
        tileCtx.fillStyle = '#c8c8c8';
        tileCtx.fillRect(0, 0, 8, 8);
        tileCtx.fillRect(8, 8, 8, 8);
        this._tile = tileCanvas;
    }

    setCanvas(canvas) {
        this._canvas = canvas;
        this._ctx = canvas ? canvas.getContext('2d') : null;
    }

    setImage(image) {
        this._image = image;
        if (image && this._imagePart.width === 0) {
            this._imagePart = { x: 0, y: 0, width: image.width, height: image.height };
        }
    }

    setImagePart(rect) {
        this._imagePart = { ...rect };
    }

    setWindowPart(rect) {
        this._windowPart = { ...rect };
    }

    setWindow(rect) {
        this._window = { ...rect };
    }

    setDisplayGrid(display) {
        this._displayGrid = display;
    }

    setDrawColor(color) {
        this._drawColor = { ...color };
    }

    setDrawLineWidth(width) {
        this._drawLineWidth = width;
    }

    setDrawFont(font) {
        this._drawFont = { ...font };
    }

    setPixelated(pixelated) {
        this._pixelated = pixelated;
    }

    setSmoothingThreshold(threshold) {
        this._smoothingThreshold = threshold;
    }

    getScale() {
        if (!this._imagePart.width || !this._windowPart.width) return 1;
        return this._windowPart.width / this._imagePart.width;
    }

    clear(color = '#000000') {
        if (!this._ctx) return;
        this._ctx.fillStyle = color;
        this._ctx.fillRect(0, 0, this._canvas.width, this._canvas.height);
    }

    getImageToWindowTransform() {
        const helper = new MV.TransformHelper();
        const partSize = this._imagePart;
        const windowSize = this._windowPart;
        if (!partSize.width || !partSize.height || !windowSize.width || !windowSize.height) {
            return helper;
        }
        const scaleX = windowSize.width / partSize.width;
        const scaleY = windowSize.height / partSize.height;
        helper.translate(this._windowPart.x, this._windowPart.y);
        helper.scale(scaleX, scaleY);
        helper.translate(-this._imagePart.x, -this._imagePart.y);
        return helper;
    }

    getWindowToImageTransform() {
        const helper = new MV.TransformHelper();
        const partSize = this._imagePart;
        const windowSize = this._windowPart;
        if (!partSize.width || !partSize.height || !windowSize.width || !windowSize.height) {
            return helper;
        }
        const scaleX = partSize.width / windowSize.width;
        const scaleY = partSize.height / windowSize.height;
        helper.translate(this._imagePart.x, this._imagePart.y);
        helper.scale(scaleX, scaleY);
        helper.translate(-this._windowPart.x, -this._windowPart.y);
        return helper;
    }

    imageToWindowPoint(point) {
        const t = this.getImageToWindowTransform();
        return t.mapPoint(point);
    }

    windowToImagePoint(point) {
        const t = this.getWindowToImageTransform();
        return t.mapPoint(point);
    }

    imageToWindowPolygon(polygon) {
        const t = this.getImageToWindowTransform();
        return t.map(polygon);
    }

    windowToImagePolygon(polygon) {
        const t = this.getWindowToImageTransform();
        return t.map(polygon);
    }

    imageToWindowRect(rect) {
        const t = this.getImageToWindowTransform();
        return t.mapRect(rect);
    }

    windowToImageRect(rect) {
        const t = this.getWindowToImageTransform();
        return t.mapRect(rect);
    }

    drawTiledPixmap(rect) {
        if (!this._ctx || !this._tile) return;
        const pattern = this._ctx.createPattern(this._tile, 'repeat');
        this._ctx.save();
        this._ctx.fillStyle = pattern;
        this._ctx.translate(rect.x, rect.y);
        this._ctx.fillRect(0, 0, rect.width, rect.height);
        this._ctx.restore();
    }

    draw() {
        if (!this._ctx) return;
        this.updateWindowSize();

        this._ctx.save();
        if (this._displayGrid) {
            this.drawTiledPixmap(this._window);
        } else {
            this._ctx.fillStyle = '#000000';
            this._ctx.fillRect(this._window.x, this._window.y, this._window.width, this._window.height);
        }

        if (!this._image || !this._windowPart.width || !this._windowPart.height || !this._imagePart.width || !this._imagePart.height) {
            this._ctx.restore();
            return;
        }

        this._ctx.save();
        this._ctx.beginPath();
        this._ctx.rect(this._windowPart.x, this._windowPart.y, this._windowPart.width, this._windowPart.height);
        this._ctx.clip();

        if (this._image) {
            // 根据缩放比例动态设置图像平滑
            const scale = this.getScale();
            if (this._pixelated || scale > this._smoothingThreshold) {
                // 放大时禁用平滑，保持像素清晰锐利
                this._ctx.imageSmoothingEnabled = false;
            } else {
                // 缩小时启用平滑，避免锯齿
                this._ctx.imageSmoothingEnabled = true;
                this._ctx.imageSmoothingQuality = 'high';
            }

            this._ctx.drawImage(
                this._image,
                this._imagePart.x, this._imagePart.y, this._imagePart.width, this._imagePart.height,
                this._windowPart.x, this._windowPart.y, this._windowPart.width, this._windowPart.height
            );
            
            // 恢复平滑设置，确保后续矢量绘制（ROI等）保持清晰平滑
            this._ctx.imageSmoothingEnabled = true;
            this._ctx.imageSmoothingQuality = 'high';
        }

        this._ctx.restore();
        this._ctx.restore();
    }

    updateWindowSize() {
        if (!this._canvas) return;
        this._window = {
            x: 0,
            y: 0,
            width: this._canvas.width,
            height: this._canvas.height
        };
    }

    resize(width, height) {
        if (this._canvas) {
            this._canvas.width = width;
            this._canvas.height = height;
        }
    }

    drawLine(x1, y1, x2, y2, color, lineWidth, dashLine = false) {
        if (!this._ctx) return;
        this._ctx.save();
        this._ctx.beginPath();
        this._ctx.moveTo(x1, y1);
        this._ctx.lineTo(x2, y2);
        this.setPen(color, lineWidth, dashLine);
        this._ctx.stroke();
        this._ctx.restore();
    }

    drawRect(x, y, w, h, color, lineWidth, fill = false) {
        if (!this._ctx) return;
        this._ctx.save();
        if (fill) {
            this._ctx.fillStyle = MV.Constants.Utils.getColorString(color);
            this._ctx.fillRect(x, y, w, h);
        } else {
            this.setPen(color, lineWidth);
            this._ctx.strokeRect(x, y, w, h);
        }
        this._ctx.restore();
    }

    drawEllipse(x, y, radiusX, radiusY, color, lineWidth, fill = false, rotation = 0) {
        if (!this._ctx) return;
        this._ctx.save();
        this._ctx.beginPath();
        this._ctx.ellipse(x, y, radiusX, radiusY, rotation * Math.PI / 180, 0, 2 * Math.PI);
        if (fill) {
            this._ctx.fillStyle = MV.Constants.Utils.getColorString(color);
            this._ctx.fill();
        } else {
            this.setPen(color, lineWidth);
            this._ctx.stroke();
        }
        this._ctx.restore();
    }

    drawPolygon(points, color, lineWidth, fill = false, close = true) {
        if (!this._ctx || !points || points.length < 2) return;
        this._ctx.save();
        this._ctx.beginPath();
        this._ctx.moveTo(points[0].x, points[0].y);
        for (let i = 1; i < points.length; i++) {
            this._ctx.lineTo(points[i].x, points[i].y);
        }
        if (close) {
            this._ctx.closePath();
        }
        if (fill) {
            this._ctx.fillStyle = MV.Constants.Utils.getColorString(color);
            this._ctx.fill();
        } else {
            this.setPen(color, lineWidth);
            this._ctx.stroke();
        }
        this._ctx.restore();
    }

    drawPolyline(points, color, lineWidth) {
        this.drawPolygon(points, color, lineWidth, false, false);
    }

    drawCircle(cx, cy, radius, color, lineWidth, fill = false) {
        this.drawEllipse(cx, cy, radius, radius, color, lineWidth, fill);
    }

    drawArc(cx, cy, radius, startAngle, endAngle, color, lineWidth) {
        if (!this._ctx) return;
        this._ctx.save();
        this._ctx.beginPath();
        this._ctx.arc(cx, cy, radius, startAngle * Math.PI / 180, endAngle * Math.PI / 180);
        this.setPen(color, lineWidth);
        this._ctx.stroke();
        this._ctx.restore();
    }

    drawArrow(sp, ep, size, color, lineWidth) {
        if (!this._ctx) return;
        this.drawLine(sp.x, sp.y, ep.x, ep.y, color, lineWidth);
        const angle = Math.atan2(ep.y - sp.y, ep.x - sp.x);
        const headAngle = Math.PI / 6;
        const x1 = ep.x - size * Math.cos(angle - headAngle);
        const y1 = ep.y - size * Math.sin(angle - headAngle);
        const x2 = ep.x - size * Math.cos(angle + headAngle);
        const y2 = ep.y - size * Math.sin(angle + headAngle);
        this.drawLine(ep.x, ep.y, x1, y1, color, lineWidth);
        this.drawLine(ep.x, ep.y, x2, y2, color, lineWidth);
    }

    drawCross(center, size, angle, color, lineWidth) {
        if (!this._ctx) return;
        const halfSize = size / 2;
        this.drawLine(center.x - halfSize, center.y, center.x + halfSize, center.y, color, lineWidth);
        this.drawLine(center.x, center.y - halfSize, center.x, center.y + halfSize, color, lineWidth);
    }

    drawText(text, x, y, color, font, align = 'left') {
        if (!this._ctx) return;
        this._ctx.save();
        this._ctx.font = MV.Constants.Utils.createFontString(font);
        this._ctx.fillStyle = MV.Constants.Utils.getColorString(color);
        this._ctx.textAlign = align;
        this._ctx.textBaseline = 'top';
        this._ctx.fillText(text, x, y);
        this._ctx.restore();
    }

    drawImageRect(img, srcRect, dstRect) {
        if (!this._ctx || !img) return;
        this._ctx.drawImage(
            img,
            srcRect.x, srcRect.y, srcRect.width, srcRect.height,
            dstRect.x, dstRect.y, dstRect.width, dstRect.height
        );
    }

    setPen(color, lineWidth, dashLine = false) {
        if (!this._ctx) return;
        this._ctx.strokeStyle = MV.Constants.Utils.getColorString(color);
        this._ctx.lineWidth = lineWidth;
        this._ctx.lineCap = 'round';
        this._ctx.lineJoin = 'round';
        if (dashLine) {
            this._ctx.setLineDash([5, 5]);
        } else {
            this._ctx.setLineDash([]);
        }
    }

    setBrush(color) {
        if (!this._ctx) return;
        this._ctx.fillStyle = MV.Constants.Utils.getColorString(color);
    }

    setClipRect(x, y, w, h) {
        if (!this._ctx) return;
        this._ctx.save();
        this._ctx.beginPath();
        this._ctx.rect(x, y, w, h);
        this._ctx.clip();
    }

    resetClip() {
        if (!this._ctx) return;
        this._ctx.restore();
    }

    getContext() {
        return this._ctx;
    }

    getCanvas() {
        return this._canvas;
    }

    getImageData(x, y, w, h) {
        if (!this._ctx) return null;
        return this._ctx.getImageData(x, y, w, h);
    }

    putImageData(imageData, x, y) {
        if (!this._ctx) return;
        this._ctx.putImageData(imageData, x, y);
    }
};

window.MV = MV;
})(window);
