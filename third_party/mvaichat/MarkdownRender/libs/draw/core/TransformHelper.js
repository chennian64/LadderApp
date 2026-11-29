(function(window) {
    'use strict';
    
    var MV = window.MV || {};
    window.MV = MV;

    MV.TransformHelper = class TransformHelper {
    constructor() {
        this._matrix = new DOMMatrix();
    }

    static create() {
        return new MV.TransformHelper();
    }

    static fromQTransform(transform) {
        const helper = new TransformHelper();
        helper._matrix = new DOMMatrix([
            transform.m11, transform.m12, 0, transform.m13,
            transform.m21, transform.m22, 0, transform.m23,
            0, 0, 1, 0,
            transform.dx, transform.dy, 0, transform.m33
        ]);
        return helper;
    }

    reset() {
        this._matrix = new DOMMatrix();
        return this;
    }

    clone() {
        const helper = new TransformHelper();
        helper._matrix = this._matrix.clone();
        return helper;
    }

    translate(x, y, z = 0) {
        this._matrix.translateSelf(x, y, z);
        return this;
    }

    rotate(angle, originX = 0, originY = 0) {
        if (originX !== 0 || originY !== 0) {
            this._matrix.translateSelf(originX, originY);
            this._matrix.rotateSelf(angle);
            this._matrix.translateSelf(-originX, -originY);
        } else {
            this._matrix.rotateSelf(angle);
        }
        return this;
    }

    scale(sx, sy = sx, sz = 1) {
        this._matrix.scaleSelf(sx, sy, sz);
        return this;
    }

    scaleLocal(sx, sy = sx) {
        this._matrix.scaleSelf(sx, sy);
        return this;
    }

    rotateLocal(angle) {
        const rad = angle * Math.PI / 180;
        const cos = Math.cos(rad);
        const sin = Math.sin(rad);
        const rotMatrix = new DOMMatrix([
            cos, sin, 0, 0,
            -sin, cos, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1
        ]);
        this._matrix = this._matrix.multiply(rotMatrix);
        return this;
    }

    translateLocal(x, y) {
        const transMatrix = new DOMMatrix([
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            x, y, 0, 1
        ]);
        this._matrix = this._matrix.multiply(transMatrix);
        return this;
    }

    invert() {
        const helper = new TransformHelper();
        try {
            helper._matrix = this._matrix.inverse();
        } catch (e) {
            helper._matrix = new DOMMatrix();
        }
        return helper;
    }

    inverted() {
        return this.invert();
    }

    mapPoint(point) {
        const p = this._matrix.transformPoint(new DOMPoint(point.x, point.y));
        return { x: p.x, y: p.y };
    }

    map(points) {
        if (!Array.isArray(points)) {
            return this.mapPoint(points);
        }
        return points.map(p => this.mapPoint(p));
    }

    mapRect(rect) {
        const x = rect.x || rect.left;
        const y = rect.y || rect.top;
        const w = rect.w || rect.width;
        const h = rect.h || rect.height;

        const p1 = this.mapPoint({ x, y });
        const p2 = this.mapPoint({ x: x + w, y: y });
        const p3 = this.mapPoint({ x: x + w, y: y + h });
        const p4 = this.mapPoint({ x: x, y: y + h });

        const minX = Math.min(p1.x, p2.x, p3.x, p4.x);
        const maxX = Math.max(p1.x, p2.x, p3.x, p4.x);
        const minY = Math.min(p1.y, p2.y, p3.y, p4.y);
        const maxY = Math.max(p1.y, p2.y, p3.y, p4.y);

        return {
            x: minX,
            y: minY,
            width: maxX - minX,
            height: maxY - minY,
            left: minX,
            top: minY,
            right: maxX,
            bottom: maxY
        };
    }

    mapPolygon(polygon) {
        return this.map(polygon);
    }

    getTranslateX() {
        return this._matrix.e;
    }

    getTranslateY() {
        return this._matrix.f;
    }

    getScaleX() {
        return Math.sqrt(this._matrix.a * this._matrix.a + this._matrix.b * this._matrix.b);
    }

    getScaleY() {
        return Math.sqrt(this._matrix.c * this._matrix.c + this._matrix.d * this._matrix.d);
    }

    getRotation() {
        return Math.atan2(this._matrix.b, this._matrix.a) * 180 / Math.PI;
    }

    multiply(right) {
        const helper = new TransformHelper();
        helper._matrix = this._matrix.multiply(right._matrix);
        return helper;
    }

    compose(right) {
        return this.multiply(right);
    }

    applyToContext(ctx) {
        ctx.setTransform(
            this._matrix.a, this._matrix.b,
            this._matrix.c, this._matrix.d,
            this._matrix.e, this._matrix.f
        );
    }

    static genTransform(center, size, angle, isInv = false) {
        const helper = new TransformHelper();
		helper.translate(center.x, center.y);
        helper.rotate(angle);
		if (size && size.width && size.height) {
            helper.scale(size.width, size.height);
        }
        if (isInv) {
            return helper.inverted();
        }
        return helper;
    }

    static identity() {
        return new TransformHelper();
    }

    get matrix() {
        return this._matrix;
    }

    get m11() { return this._matrix.a; }
    get m12() { return this._matrix.b; }
    get m13() { return 0; }
    get m14() { return 0; }
    get m21() { return this._matrix.c; }
    get m22() { return this._matrix.d; }
    get m23() { return 0; }
    get m24() { return 0; }
    get m31() { return 0; }
    get m32() { return 0; }
    get m33() { return 1; }
    get m41() { return this._matrix.e; }
    get m42() { return this._matrix.f; }
    get m43() { return 0; }
    get m44() { return 1; }

    get dx() { return this._matrix.e; }
    get dy() { return this._matrix.f; }

    toJSON() {
        return {
            a: this._matrix.a,
            b: this._matrix.b,
            c: this._matrix.c,
            d: this._matrix.d,
            e: this._matrix.e,
            f: this._matrix.f
        };
    }
};

window.MV = MV;
})(window);
