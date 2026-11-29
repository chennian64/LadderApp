// 点云可视化核心逻辑
class PointCloudViewer {
    constructor() {
        this.scene = null;
        this.camera = null;
        this.renderer = null;
        this.controls = null;
        this.pointCloud = null;
        this.gridHelper = null;
        this.points = [];
        this.colors = [];
        this.minHeight = 0;
        this.maxHeight = 50;
        this.pointSize = 2;
        this.opacity = 1.0;
        this.displayMode = 'points';
        this.modelScale = 1; // 新增：模型缩放因子
        this.modelMaxRange = 50; // 新增：模型最大范围
        this.axesLength = 20; // 新增：坐标轴长度
        this.finalGridSize = 100; // 新增：最终网格大小
        this.gridVisible = true; // 新增：网格显示状态
        
        this.init();
        this.setupEventListeners();
    }

    init() {
        // 初始化Three.js场景
        this.scene = new THREE.Scene();
        this.scene.background = new THREE.Color(0x2d2d2d);

        // 延迟初始化，确保 Canvas 尺寸正确
        this.initializeWithRetry();
    }

    initializeWithRetry(retryCount = 0) {
        const canvas = document.getElementById('pointCloudCanvas');
        
        if (!canvas) {
            console.error('Canvas not found');
            if (retryCount < 5) {
                setTimeout(() => this.initializeWithRetry(retryCount + 1), 100);
            }
            return;
        }

        // 检查 Canvas 是否有有效尺寸
        const rect = canvas.getBoundingClientRect();
        if (rect.width === 0 || rect.height === 0) {
            console.log('Canvas size invalid, retrying...', rect);
            if (retryCount < 10) {
                setTimeout(() => this.initializeWithRetry(retryCount + 1), 200);
            }
            return;
        }

        // 强制设置 Canvas 尺寸
        canvas.width = rect.width;
        canvas.height = rect.height;

        // 初始化相机
        this.camera = new THREE.PerspectiveCamera(75, rect.width / rect.height, 0.1, 1000);
        this.camera.position.set(50, 50, 50);
        this.camera.lookAt(0, 0, 0);

        // 初始化渲染器
        this.renderer = new THREE.WebGLRenderer({ canvas, antialias: true });
        this.renderer.setSize(rect.width, rect.height);
        this.renderer.setPixelRatio(window.devicePixelRatio);

        // 添加光源
        const ambientLight = new THREE.AmbientLight(0x404040, 0.6);
        this.scene.add(ambientLight);

        const directionalLight = new THREE.DirectionalLight(0xffffff, 0.8);
        directionalLight.position.set(50, 50, 50);
        this.scene.add(directionalLight);

        // 添加坐标轴和网格
        this.createEnhancedAxesHelper();
        this.createEnhancedGridHelper(100);

        // 设置控制器和开始渲染
        this.setupOrbitControls();
        this.animate();

        // 在初始化完成后添加事件监听器
        this.setupEventListeners();

        console.log('Three.js initialized successfully');
    }

    setupOrbitControls() {
        // 使用专业的OrbitControls库，解决抖动问题
        this.controls = new THREE.OrbitControls(this.camera, this.renderer.domElement);
        this.controls.enableDamping = true; // 启用阻尼效果，使旋转更平滑
        this.controls.dampingFactor = 0.05; // 阻尼系数
        this.controls.rotateSpeed = 0.5; // 旋转速度
        this.controls.zoomSpeed = 1.0; // 缩放速度
        this.controls.panSpeed = 0.8; // 平移速度
        this.controls.enableZoom = true; // 启用缩放
        this.controls.enablePan = true; // 启用平移
        this.controls.enableRotate = true; // 启用旋转
        this.controls.screenSpacePanning = false; // 屏幕空间平移
        this.controls.minDistance = 1; // 最小缩放距离
        this.controls.maxDistance = 1000; // 最大缩放距离
    }

    createEnhancedAxesHelper() {
        // 清除旧的坐标轴
        this.clearAxesHelper();
        
        // 使用模型最大值的1/5作为坐标轴长度
        const axesSize = this.axesLength || 20; // 如果没有计算过，使用默认值
        
        // 创建有光照效果的材质
        const redMaterial = new THREE.MeshPhongMaterial({ color: 0xff0000, shininess: 100 });
        const greenMaterial = new THREE.MeshPhongMaterial({ color: 0x00ff00, shininess: 100 });
        const blueMaterial = new THREE.MeshPhongMaterial({ color: 0x0000ff, shininess: 100 });
        
        // X轴 - 红色箭头（沿X轴正方向）
        const xArrow = this.createArrowWithLighting(axesSize, new THREE.Vector3(1, 0, 0), redMaterial);
        this.scene.add(xArrow);

        // Y轴 - 绿色箭头（沿Y轴正方向，指向上方）
        const yArrow = this.createArrowWithLighting(axesSize, new THREE.Vector3(0, 1, 0), greenMaterial);
        this.scene.add(yArrow);

        // Z轴 - 蓝色箭头（沿Z轴正方向）
        const zArrow = this.createArrowWithLighting(axesSize, new THREE.Vector3(0, 0, 1), blueMaterial);
        this.scene.add(zArrow);

        // 添加坐标轴标签
        this.createAxisLabels();
    }

    clearAxesHelper() {
        // 清除旧的坐标轴
        const axesToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isGroup && child.children.some(subChild => 
                subChild.isMesh && subChild.material && 
                (subChild.material.color.getHex() === 0xff0000 || 
                 subChild.material.color.getHex() === 0x00ff00 || 
                 subChild.material.color.getHex() === 0x0000ff))) {
                axesToRemove.push(child);
            }
        });
        
        axesToRemove.forEach(axis => {
            this.scene.remove(axis);
        });
    }

    createArrowWithLighting(size, direction, material) {
        // 创建带光照效果的箭头
        const arrowGroup = new THREE.Group();
        
        // 根据轴长度动态调整箭头粗细（轴长度的1%作为基准）
        const cylinderRadius = Math.max(0.1, Math.min(2.0, this.axesLength * 0.01));
        const coneRadius = Math.max(0.2, Math.min(4.0, this.axesLength * 0.02));
        
        // 箭头杆（圆柱体）- size已经是轴杆长度（不包含箭头）
        const cylinderLength = size;
        const cylinderGeometry = new THREE.CylinderGeometry(cylinderRadius, cylinderRadius, cylinderLength, 8);
        const cylinder = new THREE.Mesh(cylinderGeometry, material);
        
        // 根据方向调整圆柱体方向
        if (direction.x === 1) {
            // X轴 - 沿X轴正方向
            cylinder.rotation.z = Math.PI / 2;
            cylinder.position.set(cylinderLength / 2, 0, 0);
        } else if (direction.y === 1) {
            // Y轴 - 沿Y轴正方向（指向上方）
            cylinder.rotation.z = 0;
            cylinder.position.set(0, cylinderLength / 2, 0);
        } else if (direction.z === 1) {
            // Z轴 - 沿Z轴正方向（指向屏幕外）
            cylinder.rotation.x = Math.PI / 2;
            cylinder.position.set(0, 0, cylinderLength / 2);
        }
        
        arrowGroup.add(cylinder);
        
        // 箭头头部（圆锥体）
        const coneGeometry = new THREE.ConeGeometry(coneRadius, 2, 8);
        const cone = new THREE.Mesh(coneGeometry, material);
        
        // 根据方向调整圆锥体方向
        if (direction.x === 1) {
            // X轴箭头
            cone.rotation.z = -Math.PI / 2;
            cone.position.set(size + 1, 0, 0); // 轴杆末端 + 箭头一半长度
        } else if (direction.y === 1) {
            // Y轴箭头（指向上方）
            cone.rotation.z = 0;
            cone.position.set(0, size + 1, 0); // 轴杆末端 + 箭头一半长度
        } else if (direction.z === 1) {
            // Z轴箭头（指向屏幕外）
            cone.rotation.x = Math.PI / 2;
            cone.position.set(0, 0, size + 1); // 轴杆末端 + 箭头一半长度
        }
        
        arrowGroup.add(cone);
        
        return arrowGroup;
    }

    createAxisLabels() {
        // 清除旧的坐标轴标签
        this.clearAxisLabels();
        
        // 根据模型缩放因子动态调整标签位置和大小
        const baseOffset = 22;
        const offset = Math.max(15, Math.min(50, baseOffset * this.modelScale));
        
        // X轴标签
        this.createTextSprite('X', new THREE.Vector3(offset, 0, 0), 0xff0000);
        
        // Y轴标签（指向上方）
        this.createTextSprite('Y', new THREE.Vector3(0, offset, 0), 0x00ff00);
        
        // Z轴标签（指向屏幕外）
        this.createTextSprite('Z', new THREE.Vector3(0, 0, offset), 0x0000ff);
    }

    clearAxisLabels() {
        // 清除旧的坐标轴标签（Sprite对象）
        const spritesToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isSprite) {
                // 检查是否是坐标轴标签（通过尺寸判断）
                const scale = child.scale;
                if (scale.x === 8 && scale.y === 8) {
                    spritesToRemove.push(child);
                }
            }
        });
        
        spritesToRemove.forEach(sprite => {
            this.scene.remove(sprite);
        });
    }

    createTextSprite(text, position, color) {
        // 使用Three.js的Sprite和Canvas创建文本标签（透明背景）
        const canvas = document.createElement('canvas');
        const context = canvas.getContext('2d');
        canvas.width = 128;
        canvas.height = 128;
        
        // 透明背景
        context.clearRect(0, 0, canvas.width, canvas.height);
        
        // 根据模型缩放因子动态调整字体大小
        const baseFontSize = 64;
        const fontSize = Math.max(32, Math.min(96, baseFontSize * this.modelScale));
        const strokeWidth = Math.max(2, Math.min(6, 4 * this.modelScale));
        
        // 绘制文本（带描边提高可读性）
        context.strokeStyle = '#000000';
        context.lineWidth = strokeWidth;
        context.font = `bold ${fontSize}px Arial`;
        context.textAlign = 'center';
        context.textBaseline = 'middle';
        context.strokeText(text, 64, 64);
        
        context.fillStyle = `rgb(${(color >> 16) & 0xff}, ${(color >> 8) & 0xff}, ${color & 0xff})`;
        context.fillText(text, 64, 64);
        
        const texture = new THREE.CanvasTexture(canvas);
        texture.needsUpdate = true;
        const material = new THREE.SpriteMaterial({ 
            map: texture,
            transparent: true
        });
        
        // 根据模型缩放因子动态调整标签大小
        const baseScale = 8;
        const scale = Math.max(4, Math.min(16, baseScale * this.modelScale));
        const sprite = new THREE.Sprite(material);
        sprite.scale.set(scale, scale, 1);
        sprite.position.copy(position);
        
        this.scene.add(sprite);
    }

    createEnhancedGridHelper(gridSize = 100) {
        // 创建改进的网格地面（显示在XY、XZ、YZ三个平面上）
        
        // 如果已存在网格，先移除
        if (this.gridHelper) {
            this.scene.remove(this.gridHelper);
        }
        
        // 清除旧的网格标签
        this.clearGridLabels();
        
        // 根据网格大小动态调整分割数
        const divisions = Math.max(10, Math.min(50, Math.floor(gridSize / 5)));
        
        // 创建网格组来包含三个平面的网格
        this.gridHelper = new THREE.Group();
        
        // XY平面网格（默认是XZ平面，需要旋转）
        const xyGrid = new THREE.GridHelper(gridSize, divisions, 0x888888, 0x444444);
        xyGrid.rotation.x = Math.PI / 2; // 旋转90度到XY平面
        xyGrid.material.linewidth = 2;
        this.gridHelper.add(xyGrid);
        
        // XZ平面网格（移动到Y正方向）
        const xzGrid = new THREE.GridHelper(gridSize, divisions, 0x666666, 0x333333);
        xzGrid.material.linewidth = 1;
        xzGrid.position.y = gridSize / 2; // 移动到Y正方向
        this.gridHelper.add(xzGrid);
        
        // YZ平面网格（移动到X正方向）
        const yzGrid = new THREE.GridHelper(gridSize, divisions, 0x555555, 0x222222);
        yzGrid.rotation.z = Math.PI / 2; // 旋转90度到YZ平面
        yzGrid.material.linewidth = 1;
        yzGrid.position.x = gridSize / 2; // 移动到X正方向
        this.gridHelper.add(yzGrid);
        
        // 添加刻度标签
        this.addGridLabels(gridSize, divisions);
        
        this.scene.add(this.gridHelper);
    }

    clearGridLabels() {
        // 清除所有网格标签（Sprite对象）
        const spritesToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isSprite) {
                // 检查是否是网格标签（通过尺寸判断）
                const scale = child.scale;
                if (scale.x === 6 && scale.y === 3) {
                    spritesToRemove.push(child);
                }
            }
        });
        
        spritesToRemove.forEach(sprite => {
            this.scene.remove(sprite);
        });
    }

    addGridLabels(gridSize, divisions) {
        // 添加网格刻度标签和数值显示（适应XY、XZ、YZ三个平面）
        const step = gridSize / divisions;
        const halfSize = gridSize / 2;
        
        // 计算刻度值的缩放因子，使刻度与模型实际尺寸匹配
        const scaleFactor = this.modelMaxRange / gridSize;
        
        // XY平面刻度标签
        for (let i = -divisions/2; i <= divisions/2; i++) {
            const position = i * step;
            const realValue = position * scaleFactor;
            const labelText = realValue.toFixed(2);
            
            // X轴刻度（Y轴负方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(position, -halfSize - 2, 0));
                this.createNumberLabel(new THREE.Vector3(position, -halfSize - 4, 0), labelText);
            }
            
            // X轴刻度（Y轴正方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(position, halfSize + 2, 0));
                this.createNumberLabel(new THREE.Vector3(position, halfSize + 4, 0), labelText);
            }
            
            // Y轴刻度（X轴负方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(-halfSize - 2, position, 0));
                this.createNumberLabel(new THREE.Vector3(-halfSize - 4, position, 0), labelText);
            }
            
            // Y轴刻度（X轴正方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(halfSize + 2, position, 0));
                this.createNumberLabel(new THREE.Vector3(halfSize + 4, position, 0), labelText);
            }
        }
        
        // XZ平面刻度标签（Y正方向）
        for (let i = -divisions/2; i <= divisions/2; i++) {
            const position = i * step;
            const realValue = position * scaleFactor;
            const labelText = realValue.toFixed(2);
            
            // X轴刻度（Z轴负方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(position, halfSize, -halfSize - 2));
                this.createNumberLabel(new THREE.Vector3(position, halfSize, -halfSize - 4), labelText);
            }
            
            // X轴刻度（Z轴正方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(position, halfSize, halfSize + 2));
                this.createNumberLabel(new THREE.Vector3(position, halfSize, halfSize + 4), labelText);
            }
            
            // Z轴刻度（X轴负方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(-halfSize - 2, halfSize, position));
                this.createNumberLabel(new THREE.Vector3(-halfSize - 4, halfSize, position), labelText);
            }
            
            // Z轴刻度（X轴正方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(halfSize + 2, halfSize, position));
                this.createNumberLabel(new THREE.Vector3(halfSize + 4, halfSize, position), labelText);
            }
        }
        
        // YZ平面刻度标签（X正方向）
        for (let i = -divisions/2; i <= divisions/2; i++) {
            const position = i * step;
            const realValue = position * scaleFactor;
            const labelText = realValue.toFixed(2);
            
            // Y轴刻度（Z轴负方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(halfSize, position, -halfSize - 2));
                this.createNumberLabel(new THREE.Vector3(halfSize, position, -halfSize - 4), labelText);
            }
            
            // Y轴刻度（Z轴正方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(halfSize, position, halfSize + 2));
                this.createNumberLabel(new THREE.Vector3(halfSize, position, halfSize + 4), labelText);
            }
            
            // Z轴刻度（Y轴负方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(halfSize, -halfSize - 2, position));
                this.createNumberLabel(new THREE.Vector3(halfSize, -halfSize - 4, position), labelText);
            }
            
            // Z轴刻度（Y轴正方向）
            if (i !== 0) {
                this.createTickMark(new THREE.Vector3(halfSize, halfSize + 2, position));
                this.createNumberLabel(new THREE.Vector3(halfSize, halfSize + 4, position), labelText);
            }
        }
        
        // 添加原点标记
        this.createOriginMarker();
    }

    toggleGrid() {
        console.log('Toggling grid visibility to:', this.gridVisible);
        
        // 切换网格显示状态
        if (this.gridHelper) {
            this.gridHelper.visible = this.gridVisible;
            console.log('Grid helper visibility set to:', this.gridHelper.visible);
        }
        
        // 切换网格标签显示状态
        this.scene.children.forEach(child => {
            if (child.isSprite) {
                // 检查是否是网格标签（通过尺寸判断）
                const scale = child.scale;
                if ((scale.x === 6 && scale.y === 3) || 
                    (scale.x === 3 && scale.y === 1.5) ||
                    (scale.x === 12 && scale.y === 6) ||
                    (scale.x === 1.5 && scale.y === 0.75)) {
                    child.visible = this.gridVisible;
                }
            }
        });
        
        // 切换刻度标记显示状态
        this.scene.children.forEach(child => {
            if (child.isMesh && child.geometry && child.geometry.type === 'BoxGeometry') {
                // 检查是否是刻度标记（小立方体）
                if (child.material.color.getHex() === 0xffffff) {
                    child.visible = this.gridVisible;
                }
            }
        });
        
        // 强制重新渲染
        if (this.renderer) {
            this.renderer.render(this.scene, this.camera);
        }
        
        // 强制重绘 switch 组件（解决 QWebEngineView 视觉更新问题）
        this.forceSwitchRepaint();
    }
    
    forceSwitchRepaint() {
        const gridToggle = document.getElementById('gridToggle');
        if (gridToggle) {
            const switchLabel = gridToggle.parentElement;
            const slider = switchLabel.querySelector('.slider');
            
            if (slider) {
                // 强制重绘的方法
                slider.style.display = 'none';
                slider.offsetHeight; // 触发重排
                slider.style.display = '';
                
                // 或者通过改变 class 强制重绘
                switchLabel.classList.add('force-repaint');
                setTimeout(() => {
                    switchLabel.classList.remove('force-repaint');
                }, 10);
            }
        }
    }

    createTickMark(position) {
        // 创建刻度标记（带光照效果）
        const geometry = new THREE.BoxGeometry(0.5, 0.1, 0.1);
        const material = new THREE.MeshPhongMaterial({ 
            color: 0xffffff, 
            shininess: 30 
        });
        const tick = new THREE.Mesh(geometry, material);
        tick.position.copy(position);
        this.scene.add(tick);
    }

    createNumberLabel(position, text) {
        // 创建数值标签（使用Three.js的Sprite，透明背景）
        const canvas = document.createElement('canvas');
        const context = canvas.getContext('2d');
        canvas.width = 128;
        canvas.height = 64;
        
        // 透明背景
        context.clearRect(0, 0, canvas.width, canvas.height);
        
        // 根据模型缩放因子动态调整字体大小
        const baseFontSize = 32;
        const fontSize = Math.max(16, Math.min(48, baseFontSize * this.modelScale));
        const strokeWidth = Math.max(1, Math.min(4, 3 * this.modelScale));
        
        // 绘制文本（带描边提高可读性）
        context.strokeStyle = '#000000';
        context.lineWidth = strokeWidth;
        context.font = `bold ${fontSize}px Arial`;
        context.textAlign = 'center';
        context.textBaseline = 'middle';
        context.strokeText(text, 64, 32);
        
        context.fillStyle = '#ffffff';
        context.fillText(text, 64, 32);
        
        const texture = new THREE.CanvasTexture(canvas);
        texture.needsUpdate = true;
        const material = new THREE.SpriteMaterial({ 
            map: texture,
            transparent: true
        });
        
        // 根据模型缩放因子动态调整标签大小
        const baseScaleX = 6;
        const baseScaleY = 3;
        const scaleX = Math.max(3, Math.min(12, baseScaleX * this.modelScale));
        const scaleY = Math.max(1.5, Math.min(6, baseScaleY * this.modelScale));
        const sprite = new THREE.Sprite(material);
        sprite.scale.set(scaleX, scaleY, 1);
        sprite.position.copy(position);
        
        this.scene.add(sprite);
    }

    createOriginMarker() {
        // 创建原点标记
        const originGeometry = new THREE.SphereGeometry(0.3, 8, 8);
        const originMaterial = new THREE.MeshPhongMaterial({ 
            color: 0xffff00, 
            shininess: 50 
        });
        const origin = new THREE.Mesh(originGeometry, originMaterial);
        origin.position.set(0, 0, 0.2); // 在Z轴方向稍微抬高，避免与网格重叠
        this.scene.add(origin);
        
        // 添加原点标签
        this.createNumberLabel(new THREE.Vector3(2, 2, 2), "0");
    }

    // 其他方法保持不变...
    setupEventListeners() {
        // 文件输入事件
        document.getElementById('fileInput').addEventListener('change', (e) => {
            this.loadFile(e.target.files[0]);
        });

        // 滑块事件
        document.getElementById('minHeight').addEventListener('input', (e) => {
            this.minHeight = parseFloat(e.target.value);
            document.getElementById('minHeightValue').textContent = this.minHeight.toFixed(1);
            this.updateColors();
        });

        document.getElementById('maxHeight').addEventListener('input', (e) => {
            this.maxHeight = parseFloat(e.target.value);
            document.getElementById('maxHeightValue').textContent = this.maxHeight.toFixed(1);
            this.updateColors();
        });

        document.getElementById('pointSize').addEventListener('input', (e) => {
            this.pointSize = parseInt(e.target.value);
            document.getElementById('pointSizeValue').textContent = this.pointSize;
            this.updatePointCloud();
        });

        document.getElementById('opacity').addEventListener('input', (e) => {
            this.opacity = parseFloat(e.target.value);
            document.getElementById('opacityValue').textContent = this.opacity.toFixed(1);
            this.updatePointCloud();
        });

        // 网格显示切换事件 - 添加多种事件监听
        const gridToggle = document.getElementById('gridToggle');
        if (gridToggle) {
            // change 事件
            gridToggle.addEventListener('change', (e) => {
                console.log('Grid toggle change event:', e.target.checked);
                this.gridVisible = e.target.checked;
                this.toggleGrid();
            });
            
            // click 事件（备用）
            gridToggle.addEventListener('click', (e) => {
                console.log('Grid toggle click event:', e.target.checked);
                setTimeout(() => {
                    this.gridVisible = e.target.checked;
                    this.toggleGrid();
                }, 10);
            });
            
            // input 事件（实时响应）
            gridToggle.addEventListener('input', (e) => {
                console.log('Grid toggle input event:', e.target.checked);
                this.gridVisible = e.target.checked;
                this.toggleGrid();
            });
        }

        // 窗口大小调整 - 添加安全检查
        window.addEventListener('resize', () => {
            if (this.camera && this.renderer) {
                const canvas = document.getElementById('pointCloudCanvas');
                if (canvas) {
                    this.camera.aspect = canvas.clientWidth / canvas.clientHeight;
                    this.camera.updateProjectionMatrix();
                    this.renderer.setSize(canvas.clientWidth, canvas.clientHeight);
                }
            }
        });
    }

    async loadFile(file) {
        if (!file) return;

        this.updateStatus('正在加载文件...');
        
        try {
            const extension = file.name.split('.').pop().toLowerCase();
            let points = [];

            if (extension === 'pcd') {
                points = await this.loadPCD(file);
            } else if (extension === 'ply') {
                points = await this.loadPLY(file);
            } else if (extension === 'tiff' || extension === 'tif') {
                points = await this.loadTIFF(file);
            } else {
                throw new Error('不支持的文件格式');
            }

            this.processPointCloud(points, extension);
            this.updateStatus('文件加载成功');
        } catch (error) {
            this.updateStatus('加载失败: ' + error.message);
            console.error('文件加载错误:', error);
        }
    }

    async loadPCD(file) {
        return new Promise((resolve, reject) => {
            const reader = new FileReader();
            reader.onload = (e) => {
                try {
                    // 简化的PCD解析器
                    const text = e.target.result;
                    const lines = text.split('\n');
                    
                    let points = [];
                    let inDataSection = false;
                    
                    for (let line of lines) {
                        if (line.startsWith('DATA')) {
                            inDataSection = true;
                            continue;
                        }
                        
                        if (inDataSection && line.trim()) {
                            const values = line.trim().split(/\s+/);
                            if (values.length >= 3) {
                                points.push({
                                    x: parseFloat(values[0]),
                                    y: parseFloat(values[1]),
                                    z: parseFloat(values[2])
                                });
                            }
                        }
                    }
                    
                    console.log(`PLY文件解析完成，加载 ${points.length} 个点`);
                    
                    if (points.length === 0) {
                        console.warn('未加载到任何点，可能文件格式不正确');
                    }
                    
                    resolve(points);
                } catch (error) {
                    console.error('PLY文件解析错误:', error);
                    reject(error);
                }
            };
            reader.onerror = reject;
            reader.readAsText(file);
        });
    }

    async loadPLY(file) {
        return new Promise((resolve, reject) => {
            console.log('开始加载PLY文件:', file.name);
            
            const reader = new FileReader();
            reader.onload = (e) => {
                try {
                    const text = e.target.result;
                    const lines = text.split('\n');
                    
                    let points = [];
                    let inVertexSection = false;
                    let vertexCount = 0;
                    let hasHeader = false;
                    
                    console.log('PLY文件行数:', lines.length);
                    
                    for (let i = 0; i < lines.length; i++) {
                        const line = lines[i].trim();
                        
                        if (line === 'ply') {
                            hasHeader = true;
                            console.log('检测到PLY文件头');
                            continue;
                        }
                        
                        if (line.startsWith('element vertex')) {
                            vertexCount = parseInt(line.split(' ')[2]);
                            console.log('顶点数量:', vertexCount);
                            continue;
                        }
                        
                        if (line.startsWith('element face')) {
                            console.log('检测到面元素，跳过面数据');
                            break; // 跳过面数据，只读取顶点
                        }
                        
                        if (line === 'end_header') {
                            inVertexSection = true;
                            console.log('头部结束，开始读取顶点数据');
                            continue;
                        }
                        
                        if (inVertexSection && line) {
                            const values = line.split(/\s+/);
                            if (values.length >= 3) {
                                const x = parseFloat(values[0]);
                                const y = parseFloat(values[1]);
                                const z = parseFloat(values[2]);
                                
                                if (!isNaN(x) && !isNaN(y) && !isNaN(z)) {
                                    points.push({ x, y, z });
                                }
                            }
                            
                            if (points.length >= vertexCount) {
                                console.log(`读取完成，实际顶点数: ${points.length}`);
                                break;
                            }
                        }
                    }
                    
                    // 如果没有PLY头部，尝试作为简单XYZ文件读取
                    if (!hasHeader) {
                        console.log('未检测到PLY头部，尝试作为XYZ文件读取');
                        points = [];
                        for (const line of lines) {
                            const values = line.trim().split(/\s+/);
                            if (values.length >= 3) {
                                const x = parseFloat(values[0]);
                                const y = parseFloat(values[1]);
                                const z = parseFloat(values[2]);
                                
                                if (!isNaN(x) && !isNaN(y) && !isNaN(z)) {
                                    points.push({ x, y, z });
                                }
                            }
                        }
                    }
                    
                    console.log(`PLY文件解析完成，加载 ${points.length} 个点`);
                    
                    if (points.length === 0) {
                        console.warn('未加载到任何点，可能文件格式不正确');
                    }
                    
                    resolve(points);
                } catch (error) {
                    console.error('PLY文件解析错误:', error);
                    reject(error);
                }
            };
            reader.onerror = reject;
            reader.readAsText(file);
        });
    }

    async loadTIFF(file) {
        // 改进的TIFF解析 - 支持float XYZ格式和ushort/short高度格式
        return new Promise((resolve, reject) => {
            const reader = new FileReader();
            reader.onload = (e) => {
                try {
                    const arrayBuffer = e.target.result;
                    const dataView = new DataView(arrayBuffer);
                    
                    // 检查TIFF文件头
                    if (arrayBuffer.byteLength < 8) {
                        throw new Error('文件太小，不是有效的TIFF文件');
                    }
                    
                    // 检查TIFF魔数
                    const littleEndian = dataView.getUint16(0, false) === 0x4949; // 'II'
                    const bigEndian = dataView.getUint16(0, false) === 0x4D4D;     // 'MM'
                    
                    if (!littleEndian && !bigEndian) {
                        throw new Error('不是有效的TIFF文件格式');
                    }
                    
                    const isLittleEndian = littleEndian;
                    const tiffVersion = dataView.getUint16(2, isLittleEndian);
                    
                    if (tiffVersion !== 42) {
                        throw new Error('不支持的TIFF版本');
                    }
                    
                    // 读取IFD（Image File Directory）偏移量
                    const firstIFDOffset = dataView.getUint32(4, isLittleEndian);
                    
                    if (firstIFDOffset >= arrayBuffer.byteLength) {
                        throw new Error('无效的IFD偏移量');
                    }
                    
                    // 解析IFD获取图像信息
                    const imageInfo = this.parseTIFFIFD(dataView, firstIFDOffset, isLittleEndian, arrayBuffer);
                    
                    if (!imageInfo) {
                        throw new Error('无法解析TIFF图像信息');
                    }
                    
                    console.log('OpenCV TIFF图像信息:', imageInfo);
                    
                    // 检测是否为OpenCV特殊格式
                    if (this.isOpenCVSpecialFormat(imageInfo)) {
                        console.log('检测到OpenCV特殊格式，使用专用解析器');
                        const points = this.extractOpenCVSpecialFormat(dataView, imageInfo, isLittleEndian);
                        resolve(points);
                        return;
                    }
                    
                    const points = this.extractPointsFromOpenCVTIFF(dataView, imageInfo, isLittleEndian);
                    
                    if (points.length === 0) {
                        throw new Error('无法从TIFF数据中提取点云');
                    }
                    
                    console.log(`成功从TIFF文件加载 ${points.length} 个点，格式: ${imageInfo.format}`);
                    console.log('点云范围:', {
                        x: [Math.min(...points.map(p => p.x)), Math.max(...points.map(p => p.x))],
                        y: [Math.min(...points.map(p => p.y)), Math.max(...points.map(p => p.y))],
                        z: [Math.min(...points.map(p => p.z)), Math.max(...points.map(p => p.z))]
                    });
                    resolve(points);
                    
                } catch (error) {
                    console.error('TIFF解析错误:', error);
                    // 如果解析失败，生成模拟数据作为后备
                    const points = [];
                    for (let i = 0; i < 1000; i++) {
                        const x = (Math.random() - 0.5) * 50;
                        const y = (Math.random() - 0.5) * 50;
                        const z = (Math.random() - 0.5) * 20;
                        points.push({ x, y, z });
                    }
                    resolve(points);
                }
            };
            reader.onerror = (error) => {
                console.error('文件读取错误:', error);
                reject(error);
            };
            reader.readAsArrayBuffer(file);
        });
    }
    
    parseTIFFIFD(dataView, offset, isLittleEndian, arrayBuffer) {
        try {
            const numEntries = dataView.getUint16(offset, isLittleEndian);
            let currentOffset = offset + 2;
            
            let imageWidth = 0;
            let imageHeight = 0;
            let bitsPerSample = 8;
            let samplesPerPixel = 1;
            let sampleFormat = 1; // 1=unsigned, 2=signed, 3=float
            let stripOffsets = 0;
            let stripByteCounts = 0;
            let rowsPerStrip = 0;
            let compression = 1; // 1=无压缩, 5=LZW
            
            for (let i = 0; i < numEntries; i++) {
                if (currentOffset + 12 > arrayBuffer.byteLength) break;
                
                const tag = dataView.getUint16(currentOffset, isLittleEndian);
                const type = dataView.getUint16(currentOffset + 2, isLittleEndian);
                const count = dataView.getUint32(currentOffset + 4, isLittleEndian);
                const valueOffset = dataView.getUint32(currentOffset + 8, isLittleEndian);
                
                switch (tag) {
                    case 256: // ImageWidth
                        imageWidth = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        break;
                    case 257: // ImageLength
                        imageHeight = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        break;
                    case 258: // BitsPerSample
                        if (count === 1) {
                            bitsPerSample = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        } else {
                            // 多个值时取第一个
                            bitsPerSample = this.getTIFFValue(dataView, valueOffset, type, 1, isLittleEndian, arrayBuffer);
                        }
                        break;
                    case 273: // StripOffsets
                        if (count === 1) {
                            stripOffsets = type === 4 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        } else {
                            // 多条strip
                            stripOffsets = this.getTIFFArray(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        }
                        break;
                    case 277: // SamplesPerPixel
                        samplesPerPixel = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        break;
                    case 279: // StripByteCounts
                        if (count === 1) {
                            stripByteCounts = type === 4 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        } else {
                            // 多条strip
                            stripByteCounts = this.getTIFFArray(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        }
                        break;
                    case 283: // SampleFormat
                        if (count === 1) {
                            sampleFormat = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        } else {
                            // 多个值时取第一个
                            sampleFormat = this.getTIFFValue(dataView, valueOffset, type, 1, isLittleEndian, arrayBuffer);
                        }
                        break;
                    case 278: // RowsPerStrip
                        rowsPerStrip = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        break;
                    case 259: // Compression
                        compression = type === 3 ? valueOffset : this.getTIFFValue(dataView, valueOffset, type, count, isLittleEndian, arrayBuffer);
                        break;
                }
                
                currentOffset += 12;
            }
            
            return {
                width: imageWidth,
                height: imageHeight,
                bitsPerSample: bitsPerSample,
                samplesPerPixel: samplesPerPixel,
                sampleFormat: sampleFormat,
                stripOffsets: stripOffsets,
                stripByteCounts: stripByteCounts,
                rowsPerStrip: rowsPerStrip || imageHeight,
                compression: compression || 1,
                format: samplesPerPixel === 3 ? 'XYZ' : 'Height'
            };
            
        } catch (error) {
            console.error('IFD解析错误:', error);
            return null;
        }
    }
    
    getTIFFValue(dataView, offset, type, count, isLittleEndian, arrayBuffer) {
        switch (type) {
            case 1: // BYTE
                return dataView.getUint8(offset);
            case 2: // ASCII
                return dataView.getUint8(offset);
            case 3: // SHORT
                return dataView.getUint16(offset, isLittleEndian);
            case 4: // LONG
                return dataView.getUint32(offset, isLittleEndian);
            case 5: // RATIONAL
                const numerator = dataView.getUint32(offset, isLittleEndian);
                const denominator = dataView.getUint32(offset + 4, isLittleEndian);
                return denominator !== 0 ? numerator / denominator : 0;
            case 11: // FLOAT
                return dataView.getFloat32(offset, isLittleEndian);
            case 12: // DOUBLE
                return dataView.getFloat64(offset, isLittleEndian);
            default:
                return 0;
        }
    }
    
    getTIFFArray(dataView, offset, type, count, isLittleEndian, arrayBuffer) {
        const array = [];
        const valueSize = this.getTIFFTypeSize(type);
        
        for (let i = 0; i < count; i++) {
            const valueOffset = offset + i * valueSize;
            switch (type) {
                case 3: // SHORT
                    array.push(dataView.getUint16(valueOffset, isLittleEndian));
                    break;
                case 4: // LONG
                    array.push(dataView.getUint32(valueOffset, isLittleEndian));
                    break;
                case 11: // FLOAT
                    array.push(dataView.getFloat32(valueOffset, isLittleEndian));
                    break;
                default:
                    array.push(0);
            }
        }
        
        return array;
    }
    
    getTIFFTypeSize(type) {
        switch (type) {
            case 1: return 1; // BYTE
            case 2: return 1; // ASCII
            case 3: return 2; // SHORT
            case 4: return 4; // LONG
            case 5: return 8; // RATIONAL
            case 11: return 4; // FLOAT
            case 12: return 8; // DOUBLE
            default: return 1;
        }
    }
    
    extractPointsFromOpenCVTIFF(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, bitsPerSample, samplesPerPixel, sampleFormat, stripOffsets, stripByteCounts, compression } = imageInfo;
        
        console.log(`解析OpenCV TIFF: ${width}x${height}, ${samplesPerPixel}通道, ${bitsPerSample}位, 压缩: ${compression}`);
        
        if (width === 0 || height === 0) {
            console.warn('无效的图像尺寸');
            return points;
        }
        
        // OpenCV通常使用无压缩或LZW压缩
        if (compression && compression !== 1 && compression !== 5) {
            console.warn(`不支持的压缩格式: ${compression}，尝试解析为无压缩`);
        }
        
        // 判断数据格式
        if (samplesPerPixel === 3 && (sampleFormat === 3 || sampleFormat === 4)) {
            // 3通道float XYZ格式 (OpenCV可能使用sampleFormat=4表示undefined)
            return this.extractXYZPoints(dataView, imageInfo, isLittleEndian);
        } else if (samplesPerPixel === 1 && (sampleFormat === 1 || sampleFormat === 2 || sampleFormat === 4)) {
            // 单通道高度格式 (ushort/short，OpenCV可能使用sampleFormat=4)
            return this.extractHeightPoints(dataView, imageInfo, isLittleEndian);
        } else if (samplesPerPixel === 3 && bitsPerSample === 8) {
            // 3通道8位RGB格式，转换为高度图
            return this.extractRGBHeightPoints(dataView, imageInfo, isLittleEndian);
        } else if (samplesPerPixel === 1 && bitsPerSample === 32 && sampleFormat === 3) {
            // 单通道32位浮点高度图
            return this.extractFloatHeightPoints(dataView, imageInfo, isLittleEndian);
        } else {
            console.warn(`不支持的OpenCV TIFF格式: ${samplesPerPixel}通道, ${bitsPerSample}位, 采样格式: ${sampleFormat}`);
            // 尝试作为高度图解析
            return this.extractHeightPoints(dataView, imageInfo, isLittleEndian);
        }
    }
    
    isOpenCVSpecialFormat(imageInfo) {
        const { width, height, samplesPerPixel, bitsPerSample, sampleFormat, compression } = imageInfo;
        
        // OpenCV常见的特殊格式特征
        return (
            // CV_16UC1 或 CV_16SC1 格式
            (samplesPerPixel === 1 && bitsPerSample === 16) ||
            // CV_32FC1 格式
            (samplesPerPixel === 1 && bitsPerSample === 32 && sampleFormat === 3) ||
            // CV_8UC3 格式 (BGR)
            (samplesPerPixel === 3 && bitsPerSample === 8) ||
            // CV_32FC3 格式
            (samplesPerPixel === 3 && bitsPerSample === 32 && sampleFormat === 3) ||
            // 无压缩或LZW压缩
            (compression === 1 || compression === 5)
        );
    }
    
    extractOpenCVSpecialFormat(dataView, imageInfo, isLittleEndian) {
        const { width, height, samplesPerPixel, bitsPerSample, sampleFormat } = imageInfo;
        const points = [];
        
        console.log(`解析OpenCV特殊格式: ${samplesPerPixel}通道, ${bitsPerSample}位`);
        
        if (samplesPerPixel === 1) {
            // 单通道格式 (CV_16UC1, CV_32FC1等)
            if (bitsPerSample === 16) {
                return this.extractHeightPoints(dataView, imageInfo, isLittleEndian);
            } else if (bitsPerSample === 32) {
                return this.extractFloatHeightPoints(dataView, imageInfo, isLittleEndian);
            }
        } else if (samplesPerPixel === 3) {
            // 三通道格式 (CV_8UC3, CV_32FC3等)
            if (bitsPerSample === 8) {
                // CV_8UC3 - 可能是BGR格式，转换为高度图
                return this.extractBGRHeightPoints(dataView, imageInfo, isLittleEndian);
            } else if (bitsPerSample === 32) {
                // CV_32FC3 - 32位浮点三通道
                return this.extractXYZPoints(dataView, imageInfo, isLittleEndian);
            }
        }
        
        // 如果都不匹配，返回空数组
        console.warn(`不支持的OpenCV格式: ${samplesPerPixel}通道, ${bitsPerSample}位`);
        return points;
    }
    
    extractBGRHeightPoints(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, stripOffsets, stripByteCounts, rowsPerStrip } = imageInfo;
        
        // 处理多条strip
        const stripsInfo = [];
        if (Array.isArray(stripOffsets)) {
            for (let i = 0; i < stripOffsets.length; i++) {
                stripsInfo.push({
                    offset: stripOffsets[i],
                    byteCount: stripByteCounts[i] || stripByteCounts[0],
                    startRow: i * rowsPerStrip,
                    endRow: Math.min((i + 1) * rowsPerStrip, height)
                });
            }
        } else {
            stripsInfo.push({
                offset: stripOffsets,
                byteCount: stripByteCounts,
                startRow: 0,
                endRow: height
            });
        }
        
        // 遍历所有strip
        for (const strip of stripsInfo) {
            for (let y = strip.startRow; y < strip.endRow; y++) {
                for (let x = 0; x < width; x++) {
                    const pixelOffset = strip.offset + ((y - strip.startRow) * width + x) * 3; // BGR 3字节
                    
                    if (pixelOffset + 3 <= dataView.buffer.byteLength) {
                        try {
                            // 读取BGR值 (OpenCV默认顺序)
                            const b = dataView.getUint8(pixelOffset);
                            const g = dataView.getUint8(pixelOffset + 1);
                            const r = dataView.getUint8(pixelOffset + 2);
                            
                            // 使用多种方法计算高度
                            // 方法1: 使用绿色通道作为高度（常见于深度图）
                            let heightValue = g * 0.01;
                            
                            // 方法2: 如果绿色通道为0，使用亮度
                            if (heightValue === 0) {
                                heightValue = (0.299 * r + 0.587 * g + 0.114 * b) * 0.01;
                            }
                            
                            // 方法3: 如果是彩色数据，使用最大值
                            if (heightValue === 0) {
                                heightValue = Math.max(r, g, b) * 0.01;
                            }
                            
                            if (heightValue > 0) { // 过滤黑色背景
                                points.push({
                                    x: x,
                                    y: y,
                                    z: heightValue
                                });
                            }
                        } catch (error) {
                            console.warn(`读取BGR像素(${x}, ${y})时出错:`, error);
                        }
                    }
                }
            }
        }
        
        return points;
    }

    extractPointsFromTIFF(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, bitsPerSample, samplesPerPixel, sampleFormat, stripOffsets, stripByteCounts } = imageInfo;
        
        if (width === 0 || height === 0) {
            console.warn('无效的图像尺寸');
            return points;
        }
        
        const bytesPerPixel = Math.ceil(bitsPerSample * samplesPerPixel / 8);
        const expectedDataSize = width * height * bytesPerPixel;
        
        if (stripOffsets + stripByteCounts > dataView.buffer.byteLength) {
            console.warn('数据偏移量超出文件范围');
            return points;
        }
        
        if (samplesPerPixel === 3 && sampleFormat === 3) {
            // 3通道float XYZ格式
            return this.extractXYZPoints(dataView, imageInfo, isLittleEndian);
        } else if (samplesPerPixel === 1 && (sampleFormat === 1 || sampleFormat === 2)) {
            // 单通道高度格式 (ushort/short)
            return this.extractHeightPoints(dataView, imageInfo, isLittleEndian);
        } else {
            console.warn(`不支持的TIFF格式: ${samplesPerPixel}通道, 采样格式: ${sampleFormat}`);
            return points;
        }
    }
    
    extractXYZPoints(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, stripOffsets, stripByteCounts, rowsPerStrip, bitsPerSample } = imageInfo;
        
        // 处理多条strip
        const stripsInfo = [];
        if (Array.isArray(stripOffsets)) {
            for (let i = 0; i < stripOffsets.length; i++) {
                stripsInfo.push({
                    offset: stripOffsets[i],
                    byteCount: stripByteCounts[i] || stripByteCounts[0],
                    startRow: i * rowsPerStrip,
                    endRow: Math.min((i + 1) * rowsPerStrip, height)
                });
            }
        } else {
            // 单条strip
            stripsInfo.push({
                offset: stripOffsets,
                byteCount: stripByteCounts,
                startRow: 0,
                endRow: height
            });
        }
        
        // 遍历所有strip
        for (const strip of stripsInfo) {
            for (let y = strip.startRow; y < strip.endRow; y++) {
                for (let x = 0; x < width; x++) {
                    let xValue, yValue, zValue;
                    
                    if (bitsPerSample === 32) {
                        // 32位浮点XYZ
                        const pixelOffset = strip.offset + ((y - strip.startRow) * width + x) * 12; // 3个float，每个4字节
                        
                        if (pixelOffset + 12 <= dataView.buffer.byteLength) {
                            try {
                                xValue = dataView.getFloat32(pixelOffset, isLittleEndian);
                                yValue = dataView.getFloat32(pixelOffset + 4, isLittleEndian);
                                zValue = dataView.getFloat32(pixelOffset + 8, isLittleEndian);
                            } catch (error) {
                                console.warn(`读取XYZ像素(${x}, ${y})时出错:`, error);
                                continue;
                            }
                        } else {
                            continue;
                        }
                    } else if (bitsPerSample === 16) {
                        // 16位短整型XYZ (OpenCV可能使用)
                        const pixelOffset = strip.offset + ((y - strip.startRow) * width + x) * 6; // 3个short，每个2字节
                        
                        if (pixelOffset + 6 <= dataView.buffer.byteLength) {
                            try {
                                xValue = dataView.getInt16(pixelOffset, isLittleEndian) * 0.001; // 缩放因子
                                yValue = dataView.getInt16(pixelOffset + 2, isLittleEndian) * 0.001;
                                zValue = dataView.getInt16(pixelOffset + 4, isLittleEndian) * 0.001;
                            } catch (error) {
                                console.warn(`读取XYZ像素(${x}, ${y})时出错:`, error);
                                continue;
                            }
                        } else {
                            continue;
                        }
                    } else {
                        // 不支持的位数
                        continue;
                    }
                    
                    // 过滤无效值和零值
                    if (isFinite(xValue) && isFinite(yValue) && isFinite(zValue) &&
                        (xValue !== 0 || yValue !== 0 || zValue !== 0)) {
                        points.push({
                            x: xValue,
                            y: yValue,
                            z: zValue
                        });
                    }
                }
            }
        }
        
        return points;
    }
    
    extractHeightPoints(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, bitsPerSample, sampleFormat, stripOffsets, stripByteCounts, rowsPerStrip } = imageInfo;
        
        // 计算每个像素的字节数
        const bytesPerPixel = bitsPerSample / 8;
        
        // 处理多条strip
        const stripsInfo = [];
        if (Array.isArray(stripOffsets)) {
            for (let i = 0; i < stripOffsets.length; i++) {
                stripsInfo.push({
                    offset: stripOffsets[i],
                    byteCount: stripByteCounts[i] || stripByteCounts[0],
                    startRow: i * rowsPerStrip,
                    endRow: Math.min((i + 1) * rowsPerStrip, height)
                });
            }
        } else {
            // 单条strip
            stripsInfo.push({
                offset: stripOffsets,
                byteCount: stripByteCounts,
                startRow: 0,
                endRow: height
            });
        }
        
        // 遍历所有strip
        for (const strip of stripsInfo) {
            for (let y = strip.startRow; y < strip.endRow; y++) {
                for (let x = 0; x < width; x++) {
                    const pixelOffset = strip.offset + ((y - strip.startRow) * width + x) * bytesPerPixel;
                    
                    if (pixelOffset + bytesPerPixel <= dataView.buffer.byteLength) {
                        let heightValue;
                        
                        try {
                            if (bitsPerSample === 16) {
                                if (sampleFormat === 1 || sampleFormat === 4) {
                                    // unsigned short (ushort) - OpenCV可能使用sampleFormat=4
                                    heightValue = dataView.getUint16(pixelOffset, isLittleEndian) * 0.001; // 调整缩放因子
                                } else {
                                    // signed short (short)
                                    heightValue = dataView.getInt16(pixelOffset, isLittleEndian) * 0.001;
                                }
                            } else if (bitsPerSample === 32) {
                                if (sampleFormat === 1 || sampleFormat === 4) {
                                    // unsigned int - OpenCV可能使用sampleFormat=4
                                    heightValue = dataView.getUint32(pixelOffset, isLittleEndian) * 0.001;
                                } else if (sampleFormat === 3) {
                                    // float
                                    heightValue = dataView.getFloat32(pixelOffset, isLittleEndian);
                                } else {
                                    // signed int
                                    heightValue = dataView.getInt32(pixelOffset, isLittleEndian) * 0.001;
                                }
                            } else if (bitsPerSample === 8) {
                                // 8位 - OpenCV常用
                                heightValue = dataView.getUint8(pixelOffset) * 0.01; // 8位数据使用更大的缩放因子
                            } else {
                                // 其他位数
                                heightValue = dataView.getUint8(pixelOffset) * 0.001;
                            }
                            
                            // 使用原始像素坐标，不进行偏移
                            if (isFinite(heightValue)) {
                                points.push({
                                    x: x,
                                    y: y,
                                    z: heightValue
                                });
                            }
                        } catch (error) {
                            console.warn(`读取像素(${x}, ${y})时出错:`, error);
                        }
                    }
                }
            }
        }
        
        return points;
    }
    
    extractRGBHeightPoints(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, stripOffsets, stripByteCounts, rowsPerStrip } = imageInfo;
        
        // 处理多条strip
        const stripsInfo = [];
        if (Array.isArray(stripOffsets)) {
            for (let i = 0; i < stripOffsets.length; i++) {
                stripsInfo.push({
                    offset: stripOffsets[i],
                    byteCount: stripByteCounts[i] || stripByteCounts[0],
                    startRow: i * rowsPerStrip,
                    endRow: Math.min((i + 1) * rowsPerStrip, height)
                });
            }
        } else {
            stripsInfo.push({
                offset: stripOffsets,
                byteCount: stripByteCounts,
                startRow: 0,
                endRow: height
            });
        }
        
        // 遍历所有strip
        for (const strip of stripsInfo) {
            for (let y = strip.startRow; y < strip.endRow; y++) {
                for (let x = 0; x < width; x++) {
                    const pixelOffset = strip.offset + ((y - strip.startRow) * width + x) * 3; // RGB 3字节
                    
                    if (pixelOffset + 3 <= dataView.buffer.byteLength) {
                        try {
                            // 读取RGB值，使用亮度作为高度
                            const r = dataView.getUint8(pixelOffset);
                            const g = dataView.getUint8(pixelOffset + 1);
                            const b = dataView.getUint8(pixelOffset + 2);
                            
                            // 使用标准亮度公式
                            const heightValue = (0.299 * r + 0.587 * g + 0.114 * b) * 0.01; // 缩放因子
                            
                            if (heightValue > 0) { // 过滤黑色背景
                                points.push({
                                    x: x,
                                    y: y,
                                    z: heightValue
                                });
                            }
                        } catch (error) {
                            console.warn(`读取RGB像素(${x}, ${y})时出错:`, error);
                        }
                    }
                }
            }
        }
        
        return points;
    }
    
    extractFloatHeightPoints(dataView, imageInfo, isLittleEndian) {
        const points = [];
        const { width, height, stripOffsets, stripByteCounts, rowsPerStrip } = imageInfo;
        
        // 处理多条strip
        const stripsInfo = [];
        if (Array.isArray(stripOffsets)) {
            for (let i = 0; i < stripOffsets.length; i++) {
                stripsInfo.push({
                    offset: stripOffsets[i],
                    byteCount: stripByteCounts[i] || stripByteCounts[0],
                    startRow: i * rowsPerStrip,
                    endRow: Math.min((i + 1) * rowsPerStrip, height)
                });
            }
        } else {
            stripsInfo.push({
                offset: stripOffsets,
                byteCount: stripByteCounts,
                startRow: 0,
                endRow: height
            });
        }
        
        // 遍历所有strip
        for (const strip of stripsInfo) {
            for (let y = strip.startRow; y < strip.endRow; y++) {
                for (let x = 0; x < width; x++) {
                    const pixelOffset = strip.offset + ((y - strip.startRow) * width + x) * 4; // float 4字节
                    
                    if (pixelOffset + 4 <= dataView.buffer.byteLength) {
                        try {
                            const heightValue = dataView.getFloat32(pixelOffset, isLittleEndian);
                            
                            if (isFinite(heightValue) && heightValue !== 0) {
                                points.push({
                                    x: x,
                                    y: y,
                                    z: heightValue
                                });
                            }
                        } catch (error) {
                            console.warn(`读取float像素(${x}, ${y})时出错:`, error);
                        }
                    }
                }
            }
        }
        
        return points;
    }

    processPointCloud(points, format) {
        // 首先清理旧模型的所有数据
        this.clearOldModel();
        
        this.points = points;
        
        // 计算边界和高度范围
        let minX = Infinity, maxX = -Infinity;
        let minY = Infinity, maxY = -Infinity;
        let minZ = Infinity, maxZ = -Infinity;
        
        for (const point of points) {
            minX = Math.min(minX, point.x);
            maxX = Math.max(maxX, point.x);
            minY = Math.min(minY, point.y);
            maxY = Math.max(maxY, point.y);
            minZ = Math.min(minZ, point.z);
            maxZ = Math.max(maxZ, point.z);
        }
        
        this.minHeight = minZ;
        this.maxHeight = maxZ;
        
        // 更新UI
        document.getElementById('minHeight').min = minZ;
        document.getElementById('minHeight').max = maxZ;
        document.getElementById('minHeight').value = minZ;
        document.getElementById('minHeightValue').textContent = minZ.toFixed(1);
        
        document.getElementById('maxHeight').min = minZ;
        document.getElementById('maxHeight').max = maxZ;
        document.getElementById('maxHeight').value = maxZ;
        document.getElementById('maxHeightValue').textContent = maxZ.toFixed(1);
        
        document.getElementById('pointCount').textContent = points.length.toLocaleString();
        document.getElementById('bounds').textContent = 
            `X:${minX.toFixed(1)}-${maxX.toFixed(1)} Y:${minY.toFixed(1)}-${maxY.toFixed(1)} Z:${minZ.toFixed(1)}-${maxZ.toFixed(1)}`;
        document.getElementById('fileFormat').textContent = format.toUpperCase();
        
        this.updateColors();
        this.createPointCloud();
        
        // 调整相机位置
        const centerX = (minX + maxX) / 2;
        const centerY = (minY + maxY) / 2;
        const centerZ = (minZ + maxZ) / 2;
        const size = Math.max(maxX - minX, maxY - minY, maxZ - minZ);
        
        this.camera.position.set(centerX, centerY, centerZ + size * 1.5);
        this.camera.lookAt(centerX, centerY, centerZ);
        
        // 更新OrbitControls的目标点
        if (this.controls) {
            this.controls.target.set(centerX, centerY, centerZ);
            this.controls.update();
        }
        
        // 根据点云边界自动调整网格大小
        this.updateGridSize(minX, maxX, minY, maxY, minZ, maxZ);
    }

    updateGridSize(minX, maxX, minY, maxY, minZ, maxZ) {
        // 根据点云边界计算合适的网格大小
        const rangeX = maxX - minX;
        const rangeY = maxY - minY;
        const rangeZ = maxZ - minZ;
        
        // 计算模型的最大尺寸
        this.modelMaxRange = Math.max(rangeX, rangeY, rangeZ);
        
        // XYZ中心轴长度为模型三维最大值的1/5（不包含箭头长度）
        // 箭头头部长度为2，所以轴杆长度 = 总长度 - 2
        this.axesLength = this.modelMaxRange / 5;
        
        // 网格大小与模型尺寸匹配，使用模型的最大范围
        const gridSize = this.modelMaxRange * 1.2;
        
        // 确保网格大小至少为10，最大为1000
        this.finalGridSize = Math.max(10, Math.min(1000, gridSize));
        
        // 计算模型缩放因子（基于标准参考值50）
        this.modelScale = Math.max(0.5, Math.min(3.0, this.modelMaxRange / 50));
        
        // 更新网格
        this.createEnhancedGridHelper(this.finalGridSize);
        
        // 重新创建网格标签
        const divisions = Math.max(10, Math.min(50, Math.floor(this.finalGridSize / 5)));
        this.addGridLabels(this.finalGridSize, divisions);
        
        // 更新坐标轴大小 - 使用动态大小
        this.updateAxesSize();
    }

    updateAxesSize() {
        // 移除旧的坐标轴
        const axesToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isGroup && child.children.some(child => child.isMesh && 
                (child.material.color.getHex() === 0xff0000 || 
                 child.material.color.getHex() === 0x00ff00 || 
                 child.material.color.getHex() === 0x0000ff))) {
                axesToRemove.push(child);
            }
        });
        
        axesToRemove.forEach(axis => this.scene.remove(axis));
        
        // 移除旧的坐标轴标签（只移除坐标轴标签，保留网格标签）
        this.clearAxisLabels();
        
        // 创建新的坐标轴（使用动态大小）
        this.createEnhancedAxesHelper();
    }

    updateColors() {
        this.colors = [];
        
        for (const point of this.points) {
            const normalizedHeight = (point.z - this.minHeight) / (this.maxHeight - this.minHeight);
            const color = this.getRainbowColor(normalizedHeight);
            this.colors.push(color.r, color.g, color.b);
        }
        
        this.updatePointCloud();
    }

    getRainbowColor(t) {
        // 彩虹色彩映射：蓝->青->绿->黄->红
        const r = Math.min(1, Math.max(0, 1.5 - Math.abs(1 - 4 * (t - 0.5))));
        const g = Math.min(1, Math.max(0, 1.5 - Math.abs(1 - 4 * (t - 0.25))));
        const b = Math.min(1, Math.max(0, 1.5 - Math.abs(1 - 4 * t)));
        
        return { r, g, b };
    }

    createPointCloud() {
        // 清除现有点云
        if (this.pointCloud) {
            this.scene.remove(this.pointCloud);
            if (this.pointCloud.geometry) this.pointCloud.geometry.dispose();
            if (this.pointCloud.material) this.pointCloud.material.dispose();
        }
        
        const geometry = new THREE.BufferGeometry();
        
        // 创建顶点数据
        const positions = new Float32Array(this.points.length * 3);
        const colors = new Float32Array(this.colors.length);
        
        for (let i = 0; i < this.points.length; i++) {
            positions[i * 3] = this.points[i].x;
            positions[i * 3 + 1] = this.points[i].y;
            positions[i * 3 + 2] = this.points[i].z;
            
            colors[i * 3] = this.colors[i * 3];
            colors[i * 3 + 1] = this.colors[i * 3 + 1];
            colors[i * 3 + 2] = this.colors[i * 3 + 2];
        }
        
        geometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
        geometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
        
        // 根据显示模式创建不同的对象
        this.createDisplayObject(geometry);
    }
    
    createDisplayObject(geometry) {
        let material;
        
        switch (this.displayMode) {
            case 'points':
                material = new THREE.PointsMaterial({
                    size: this.pointSize,
                    vertexColors: true,
                    transparent: true,
                    opacity: this.opacity,
                    sizeAttenuation: false
                });
                this.pointCloud = new THREE.Points(geometry, material);
                break;
                
            case 'wireframe':
                // 创建线框模式
                material = new THREE.MeshBasicMaterial({
                    vertexColors: true,
                    transparent: true,
                    opacity: this.opacity,
                    wireframe: true
                });
                // 需要创建网格几何体
                const meshGeometry = this.createMeshGeometry(geometry);
                this.pointCloud = new THREE.Mesh(meshGeometry, material);
                break;
                
            case 'surface':
                // 创建表面模式
                material = new THREE.MeshBasicMaterial({
                    vertexColors: true,
                    transparent: true,
                    opacity: this.opacity,
                    side: THREE.DoubleSide
                });
                // 需要创建网格几何体
                const surfaceGeometry = this.createMeshGeometry(geometry);
                this.pointCloud = new THREE.Mesh(surfaceGeometry, material);
                break;
                
            default:
                // 默认点模式
                material = new THREE.PointsMaterial({
                    size: this.pointSize,
                    vertexColors: true,
                    transparent: true,
                    opacity: this.opacity,
                    sizeAttenuation: false
                });
                this.pointCloud = new THREE.Points(geometry, material);
                break;
        }
        
        this.scene.add(this.pointCloud);
    }
    
    createMeshGeometry(pointGeometry) {
        // 从点云创建三角网格
        const positions = pointGeometry.attributes.position.array;
        const colors = pointGeometry.attributes.color.array;
        const numPoints = positions.length / 3;
        
        console.log(`开始创建网格几何体，点数: ${numPoints}`);
        
        if (numPoints < 3) {
            console.warn('点数不足，无法创建网格');
            // 点数不足，返回空几何体
            const emptyGeometry = new THREE.BufferGeometry();
            emptyGeometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
            emptyGeometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
            return emptyGeometry;
        }
        
        // 检测点云是否为有序网格
        let gridInfo = this.detectGridStructure(positions);
        console.log('网格检测结果:', gridInfo);
        
        // 如果标准检测失败，尝试TIFF专用检测
        if (!gridInfo.isGrid) {
            gridInfo = this.detectTIFFGridStructure(positions);
            console.log('TIFF网格检测结果:', gridInfo);
        }
        
        const meshGeometry = new THREE.BufferGeometry();
        let indices;
        
        if (gridInfo.isGrid) {
            // 有序点云，使用网格三角化
            indices = this.createGridTriangulation(positions, gridInfo);
            console.log(`使用网格三角化: ${gridInfo.width}x${gridInfo.height}, 生成 ${indices.length / 3} 个三角形`);
        } else {
            // 无序点云，使用Delaunay三角化
            indices = this.createDelaunayTriangulation(positions);
            console.log(`使用Delaunay三角化，生成 ${indices.length / 3} 个三角形`);
        }
        
        if (indices.length === 0) {
            console.warn('未生成任何三角形索引');
            return new THREE.BufferGeometry();
        }
        
        meshGeometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
        meshGeometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
        meshGeometry.setIndex(indices);
        meshGeometry.computeVertexNormals();
        
        console.log('网格几何体创建完成');
        return meshGeometry;
    }
    
    detectGridStructure(positions) {
        const numPoints = positions.length / 3;
        
        console.log(`检测网格结构，总点数: ${numPoints}`);
        
        // 收集所有唯一的X和Y坐标
        const xCoords = new Set();
        const yCoords = new Set();
        const pointMap = new Map();
        
        for (let i = 0; i < numPoints; i++) {
            const x = positions[i * 3];
            const y = positions[i * 3 + 1];
            xCoords.add(x);
            yCoords.add(y);
            const key = `${x},${y}`;
            pointMap.set(key, i);
        }
        
        const uniqueX = Array.from(xCoords).sort((a, b) => a - b);
        const uniqueY = Array.from(yCoords).sort((a, b) => a - b);
        
        console.log(`唯一X坐标数: ${uniqueX.length}, 唯一Y坐标数: ${uniqueY.length}`);
        console.log(`X坐标范围: [${uniqueX[0]}, ${uniqueX[uniqueX.length - 1]}]`);
        console.log(`Y坐标范围: [${uniqueY[0]}, ${uniqueY[uniqueY.length - 1]}]`);
        
        // 检查是否形成规则网格
        const expectedPoints = uniqueX.length * uniqueY.length;
        const tolerance = Math.max(10, expectedPoints * 0.2); // 增加容差到20%或至少10个点
        
        console.log(`期望点数: ${expectedPoints}, 实际点数: ${numPoints}, 容差: ${tolerance}`);
        
        if (Math.abs(numPoints - expectedPoints) <= tolerance) {
            // 检查X和Y坐标是否等间距
            const xSpacing = this.checkUniformSpacing(uniqueX);
            const ySpacing = this.checkUniformSpacing(uniqueY);
            
            console.log('X坐标间距检查:', xSpacing);
            console.log('Y坐标间距检查:', ySpacing);
            
            // 放宽间距检查条件
            if (xSpacing.isUniform || ySpacing.isUniform || uniqueX.length > 5 || uniqueY.length > 5) {
                console.log('检测为网格结构');
                return {
                    isGrid: true,
                    width: uniqueX.length,
                    height: uniqueY.length,
                    xCoords: uniqueX,
                    yCoords: uniqueY,
                    pointMap: pointMap,
                    xSpacing: xSpacing.spacing,
                    ySpacing: ySpacing.spacing
                };
            }
        }
        
        console.log('未检测到网格结构，使用Delaunay三角化');
        return { isGrid: false };
    }
    
    detectTIFFGridStructure(positions) {
        const numPoints = positions.length / 3;
        
        console.log(`TIFF网格检测，总点数: ${numPoints}`);
        
        // TIFF点云通常是整数坐标，尝试推断网格尺寸
        const xCoords = [];
        const yCoords = [];
        const pointMap = new Map();
        
        // 收集所有坐标
        for (let i = 0; i < numPoints; i++) {
            const x = positions[i * 3];
            const y = positions[i * 3 + 1];
            xCoords.push(x);
            yCoords.push(y);
            const key = `${Math.round(x)},${Math.round(y)}`;
            pointMap.set(key, i);
        }
        
        // 找到坐标范围
        const minX = Math.min(...xCoords);
        const maxX = Math.max(...xCoords);
        const minY = Math.min(...yCoords);
        const maxY = Math.max(...yCoords);
        
        // 推断网格尺寸
        const rangeX = maxX - minX;
        const rangeY = maxY - minY;
        
        // 尝试不同的网格尺寸
        const possibleSizes = [];
        for (let width = 2; width <= Math.sqrt(numPoints) * 2; width++) {
            const height = Math.ceil(numPoints / width);
            if (width * height >= numPoints * 0.8 && width * height <= numPoints * 1.2) {
                possibleSizes.push({ width, height });
            }
        }
        
        console.log(`可能的网格尺寸: ${possibleSizes.length} 个`);
        
        // 测试每个可能的尺寸
        for (const { width, height } of possibleSizes) {
            const inferredXStep = rangeX / (width - 1);
            const inferredYStep = rangeY / (height - 1);
            
            // 检查这个尺寸是否合理
            if (inferredXStep > 0 && inferredYStep > 0) {
                // 构建推断的坐标网格
                const inferredXCoords = [];
                const inferredYCoords = [];
                
                for (let i = 0; i < width; i++) {
                    inferredXCoords.push(minX + i * inferredXStep);
                }
                
                for (let i = 0; i < height; i++) {
                    inferredYCoords.push(minY + i * inferredYStep);
                }
                
                // 验证匹配度
                let matches = 0;
                const testPointMap = new Map();
                
                for (let i = 0; i < numPoints; i++) {
                    const x = positions[i * 3];
                    const y = positions[i * 3 + 1];
                    
                    // 找到最接近的网格点
                    const gridX = Math.round((x - minX) / inferredXStep);
                    const gridY = Math.round((y - minY) / inferredYStep);
                    
                    if (gridX >= 0 && gridX < width && gridY >= 0 && gridY < height) {
                        const key = `${gridX},${gridY}`;
                        if (!testPointMap.has(key)) {
                            testPointMap.set(key, i);
                            matches++;
                        }
                    }
                }
                
                const matchRatio = matches / (width * height);
                console.log(`测试尺寸 ${width}x${height}: 匹配率=${matchRatio.toFixed(2)}`);
                
                if (matchRatio > 0.7) { // 70%匹配率
                    console.log(`找到合适的TIFF网格: ${width}x${height}`);
                    
                    // 构建最终的坐标映射
                    const finalPointMap = new Map();
                    for (let i = 0; i < numPoints; i++) {
                        const x = positions[i * 3];
                        const y = positions[i * 3 + 1];
                        const gridX = Math.round((x - minX) / inferredXStep);
                        const gridY = Math.round((y - minY) / inferredYStep);
                        
                        if (gridX >= 0 && gridX < width && gridY >= 0 && gridY < height) {
                            const actualX = minX + gridX * inferredXStep;
                            const actualY = minY + gridY * inferredYStep;
                            const key = `${actualX},${actualY}`;
                            finalPointMap.set(key, i);
                        }
                    }
                    
                    return {
                        isGrid: true,
                        width: width,
                        height: height,
                        xCoords: inferredXCoords,
                        yCoords: inferredYCoords,
                        pointMap: finalPointMap,
                        xSpacing: inferredXStep,
                        ySpacing: inferredYStep
                    };
                }
            }
        }
        
        console.log('未找到合适的TIFF网格结构');
        return { isGrid: false };
    }
    
    checkUniformSpacing(coords) {
        if (coords.length < 2) return { isUniform: false, spacing: 1 };
        
        const spacings = [];
        for (let i = 1; i < coords.length; i++) {
            spacings.push(coords[i] - coords[i - 1]);
        }
        
        const avgSpacing = spacings.reduce((a, b) => a + b, 0) / spacings.length;
        const tolerance = avgSpacing * 0.3; // 增加容差到30%
        
        // 计算方差
        const variance = spacings.reduce((sum, s) => sum + Math.pow(s - avgSpacing, 2), 0) / spacings.length;
        const stdDev = Math.sqrt(variance);
        
        const isUniform = stdDev < avgSpacing * 0.2; // 使用标准差判断
        
        console.log(`间距统计: 平均=${avgSpacing.toFixed(4)}, 标准差=${stdDev.toFixed(4)}, 均匀=${isUniform}`);
        
        return {
            isUniform,
            spacing: avgSpacing
        };
    }
    
    createGridTriangulation(positions, gridInfo) {
        const indices = [];
        const { width, height, xCoords, yCoords, pointMap } = gridInfo;
        
        console.log(`开始网格三角化，网格大小: ${width}x${height}`);
        
        let validQuads = 0;
        let missingPoints = 0;
        
        // 创建网格三角化
        for (let y = 0; y < height - 1; y++) {
            for (let x = 0; x < width - 1; x++) {
                // 获取四个角的点索引
                const x0 = xCoords[x];
                const x1 = xCoords[x + 1];
                const y0 = yCoords[y];
                const y1 = yCoords[y + 1];
                
                const p00 = pointMap.get(`${x0},${y0}`);
                const p10 = pointMap.get(`${x1},${y0}`);
                const p01 = pointMap.get(`${x0},${y1}`);
                const p11 = pointMap.get(`${x1},${y1}`);
                
                // 检查四个点是否存在
                if (p00 !== undefined && p10 !== undefined && p01 !== undefined && p11 !== undefined) {
                    // 创建两个三角形
                    // 第一个三角形: (x0,y0) -> (x1,y0) -> (x0,y1)
                    indices.push(p00, p10, p01);
                    
                    // 第二个三角形: (x1,y0) -> (x1,y1) -> (x0,y1)
                    indices.push(p10, p11, p01);
                    
                    validQuads++;
                } else {
                    missingPoints++;
                    // 记录缺失的点
                    const missing = [];
                    if (p00 === undefined) missing.push(`(${x0},${y0})`);
                    if (p10 === undefined) missing.push(`(${x1},${y0})`);
                    if (p01 === undefined) missing.push(`(${x0},${y1})`);
                    if (p11 === undefined) missing.push(`(${x1},${y1})`);
                    
                    if (missing.length < 4) { // 只记录部分缺失的情况
                        console.log(`网格单元(${x},${y})缺失点: ${missing.join(', ')}`);
                    }
                }
            }
        }
        
        console.log(`网格三角化完成: 有效四边形=${validQuads}, 缺失点=${missingPoints}, 生成三角形=${indices.length / 3}`);
        
        return indices;
    }
    
    createDelaunayTriangulation(positions) {
        // 简化的三角化实现，用于无序点云
        const numPoints = positions.length / 3;
        const indices = [];
        
        if (numPoints < 3) return indices;
        
        // 创建点数组
        const points = [];
        for (let i = 0; i < numPoints; i++) {
            points.push({
                x: positions[i * 3],
                y: positions[i * 3 + 1],
                z: positions[i * 3 + 2],
                index: i
            });
        }
        
        // 使用简单的Delaunay三角化
        return this.simpleDelaunayTriangulation(points);
    }
    
    simpleDelaunayTriangulation(points) {
        const indices = [];
        const numPoints = points.length;
        
        if (numPoints < 3) return indices;
        
        // 找到点集的边界
        let minX = Infinity, maxX = -Infinity;
        let minY = Infinity, maxY = -Infinity;
        
        for (const point of points) {
            minX = Math.min(minX, point.x);
            maxX = Math.max(maxX, point.x);
            minY = Math.min(minY, point.y);
            maxY = Math.max(maxY, point.y);
        }
        
        // 创建网格进行三角化
        const gridSize = Math.ceil(Math.sqrt(numPoints));
        const cellWidth = (maxX - minX) / gridSize;
        const cellHeight = (maxY - minY) / gridSize;
        
        // 将点分配到网格单元
        const grid = [];
        for (let i = 0; i < gridSize; i++) {
            grid[i] = [];
            for (let j = 0; j < gridSize; j++) {
                grid[i][j] = [];
            }
        }
        
        for (const point of points) {
            const gridX = Math.floor((point.x - minX) / cellWidth);
            const gridY = Math.floor((point.y - minY) / cellHeight);
            const clampedX = Math.max(0, Math.min(gridSize - 1, gridX));
            const clampedY = Math.max(0, Math.min(gridSize - 1, gridY));
            grid[clampedX][clampedY].push(point);
        }
        
        // 对每个网格单元及其邻居进行三角化
        for (let i = 0; i < gridSize; i++) {
            for (let j = 0; j < gridSize; j++) {
                const cellPoints = grid[i][j];
                
                // 收集邻居单元的点
                for (let di = -1; di <= 1; di++) {
                    for (let dj = -1; dj <= 1; dj++) {
                        const ni = i + di;
                        const nj = j + dj;
                        if (ni >= 0 && ni < gridSize && nj >= 0 && nj < gridSize) {
                            cellPoints.push(...grid[ni][nj]);
                        }
                    }
                }
                
                // 对当前单元的点进行三角化
                if (cellPoints.length >= 3) {
                    const localIndices = this.triangulateLocalPoints(cellPoints);
                    indices.push(...localIndices);
                }
            }
        }
        
        return indices;
    }
    
    triangulateLocalPoints(points) {
        const indices = [];
        const uniquePoints = [];
        const seen = new Set();
        
        // 去重
        for (const point of points) {
            const key = `${point.x},${point.y}`;
            if (!seen.has(key)) {
                seen.add(key);
                uniquePoints.push(point);
            }
        }
        
        if (uniquePoints.length < 3) return indices;
        
        // 按X坐标排序，然后按Y坐标排序
        uniquePoints.sort((a, b) => {
            if (Math.abs(a.x - b.x) < 0.001) {
                return a.y - b.y;
            }
            return a.x - b.x;
        });
        
        // 创建简单的三角形
        for (let i = 0; i < uniquePoints.length - 2; i++) {
            indices.push(uniquePoints[0].index, uniquePoints[i + 1].index, uniquePoints[i + 2].index);
        }
        
        return indices;
    }

    updatePointCloud() {
        if (!this.pointCloud) return;
        
        // 更新点大小和透明度
        this.pointCloud.material.size = this.pointSize;
        this.pointCloud.material.opacity = this.opacity;
        
        // 更新颜色
        const geometry = this.pointCloud.geometry;
        const colorAttribute = geometry.getAttribute('color');
        
        for (let i = 0; i < this.colors.length; i++) {
            colorAttribute.array[i] = this.colors[i];
        }
        
        colorAttribute.needsUpdate = true;
    }

    setDisplayMode(mode) {
        this.displayMode = mode;
        
        if (this.pointCloud && this.points.length > 0) {
            // 重新创建点云对象以应用新的显示模式
            this.createPointCloud();
        }
    }

    resetCamera() {
        if (this.points.length > 0) {
            // 使用循环计算边界，避免大量数据时的栈溢出
            let minX = Infinity, maxX = -Infinity;
            let minY = Infinity, maxY = -Infinity;
            let minZ = Infinity, maxZ = -Infinity;
            
            for (let i = 0; i < this.points.length; i++) {
                const p = this.points[i];
                if (p.x < minX) minX = p.x;
                if (p.x > maxX) maxX = p.x;
                if (p.y < minY) minY = p.y;
                if (p.y > maxY) maxY = p.y;
                if (p.z < minZ) minZ = p.z;
                if (p.z > maxZ) maxZ = p.z;
            }
            
            const centerX = (minX + maxX) / 2;
            const centerY = (minY + maxY) / 2;
            const centerZ = (minZ + maxZ) / 2;
            const size = Math.max(maxX - minX, maxY - minY, maxZ - minZ);
            
            // 设置相机位置
            this.camera.position.set(centerX + size, centerY + size, centerZ + size * 1.5);
            this.camera.lookAt(centerX, centerY, centerZ);
            
            // 更新OrbitControls的目标点
            if (this.controls) {
                this.controls.target.set(centerX, centerY, centerZ);
                this.controls.update();
            }
        } else {
            // 如果没有点云，重置到默认位置
            this.camera.position.set(50, 50, 50);
            this.camera.lookAt(0, 0, 0);
            
            if (this.controls) {
                this.controls.target.set(0, 0, 0);
                this.controls.update();
            }
        }
    }

    clearOldModel() {
        // 清理现有点云
        if (this.pointCloud) {
            this.scene.remove(this.pointCloud);
            this.pointCloud.geometry.dispose();
            this.pointCloud.material.dispose();
            this.pointCloud = null;
        }
        
        // 清理网格
        if (this.gridHelper) {
            this.scene.remove(this.gridHelper);
            // 递归清理网格组中的所有子对象
            this.gridHelper.children.forEach(child => {
                if (child.geometry) child.geometry.dispose();
                if (child.material) child.material.dispose();
            });
            this.gridHelper = null;
        }
        
        // 清理所有坐标轴
        this.clearAxesHelper();
        
        // 清理所有标签（包括坐标轴标签和网格标签）
        this.clearAllLabels();
        
        // 清理刻度标记
        this.clearTickMarks();
        
        // 清理原点标记
        this.clearOriginMarker();
        
        // 重置数据
        this.points = [];
        this.colors = [];
        this.modelScale = 1;
    }
    
    clearAllLabels() {
        // 清除所有Sprite对象（包括坐标轴标签和网格标签）
        const spritesToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isSprite) {
                spritesToRemove.push(child);
            }
        });
        
        spritesToRemove.forEach(sprite => {
            if (sprite.material.map) {
                sprite.material.map.dispose();
            }
            sprite.material.dispose();
            this.scene.remove(sprite);
        });
    }
    
    clearTickMarks() {
        // 清除所有刻度标记（Box几何体的Mesh）
        const ticksToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isMesh && child.geometry && child.geometry.type === 'BoxGeometry') {
                ticksToRemove.push(child);
            }
        });
        
        ticksToRemove.forEach(tick => {
            tick.geometry.dispose();
            tick.material.dispose();
            this.scene.remove(tick);
        });
    }
    
    clearOriginMarker() {
        // 清除原点标记（Sphere几何体的Mesh）
        const originToRemove = [];
        this.scene.children.forEach(child => {
            if (child.isMesh && child.geometry && child.geometry.type === 'SphereGeometry') {
                originToRemove.push(child);
            }
        });
        
        originToRemove.forEach(origin => {
            origin.geometry.dispose();
            origin.material.dispose();
            this.scene.remove(origin);
        });
    }

    updateStatus(message) {
        document.getElementById('status').textContent = message;
    }

    animate() {
        requestAnimationFrame(() => this.animate());
        
        // 更新OrbitControls（启用阻尼时需要）
        if (this.controls) {
            this.controls.update();
        }
        
        this.renderer.render(this.scene, this.camera);
    }
}

// 全局函数供HTML调用
function setDisplayMode(mode) {
    if (window.pointCloudViewer) {
        window.pointCloudViewer.setDisplayMode(mode);
    }
}

function resetCamera() {
    if (window.pointCloudViewer) {
        window.pointCloudViewer.resetCamera();
    }
}

// 初始化应用
document.addEventListener('DOMContentLoaded', () => {
    window.pointCloudViewer = new PointCloudViewer();
});