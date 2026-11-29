// 全局变量
let currentData = [];
let headers = [];
let scatterChart = null;
let residualChart = null;

// DOM 元素
const fileInput = document.getElementById('file-input');
const uploadArea = document.getElementById('upload-area');
const fileInfo = document.getElementById('file-info');
const fileName = document.getElementById('file-name');
const clearFileBtn = document.getElementById('clear-file');
const dataSection = document.getElementById('data-section');
const resultsSection = document.getElementById('results-section');
const chartsSection = document.getElementById('charts-section');
const tableHead = document.getElementById('table-head');
const tableBody = document.getElementById('table-body');
const xColumnSelect = document.getElementById('x-column-select');
const yColumnSelect = document.getElementById('y-column-select');
const useInterceptCheckbox = document.getElementById('use-intercept');
const analyzeBtn = document.getElementById('analyze-btn');
const themeToggle = document.getElementById('theme-toggle');
const loadingOverlay = document.getElementById('loading-overlay');

// 回归参数转换相关元素
const regressionInputs = document.getElementById('regression-inputs');
const oldSlopeInput = document.getElementById('old-slope');
const oldInterceptInput = document.getElementById('old-intercept');
const calculateNewParamsBtn = document.getElementById('calculate-new-params');
const newParamsDiv = document.getElementById('new-params');
const calculatedSlopeSpan = document.getElementById('calculated-slope');
const calculatedInterceptSpan = document.getElementById('calculated-intercept');
const finalSlopeSpan = document.getElementById('final-slope');
const finalInterceptSpan = document.getElementById('final-intercept');

// 初始化
document.addEventListener('DOMContentLoaded', () => {
    // 检查本地存储的主题设置
    const savedTheme = localStorage.getItem('theme') || 'light';
    document.documentElement.setAttribute('data-theme', savedTheme);
    updateThemeIcon(savedTheme);
    
    // 事件监听器
    uploadArea.addEventListener('click', () => fileInput.click());
    fileInput.addEventListener('change', handleFileSelect);
    clearFileBtn.addEventListener('click', clearFile);
    analyzeBtn.addEventListener('click', analyzeData);
    themeToggle.addEventListener('click', toggleTheme);
    calculateNewParamsBtn.addEventListener('click', calculateNewRegressionParams);
    
    // 拖放功能
    uploadArea.addEventListener('dragover', (e) => {
        e.preventDefault();
        uploadArea.style.backgroundColor = 'rgba(52, 152, 219, 0.2)';
    });
    
    uploadArea.addEventListener('dragleave', () => {
        uploadArea.style.backgroundColor = 'rgba(52, 152, 219, 0.05)';
    });
    
    uploadArea.addEventListener('drop', (e) => {
        e.preventDefault();
        uploadArea.style.backgroundColor = 'rgba(52, 152, 219, 0.05)';
        
        if (e.dataTransfer.files.length) {
            fileInput.files = e.dataTransfer.files;
            handleFileSelect();
        }
    });
    
    // 列选择变化时启用/禁用分析按钮
    xColumnSelect.addEventListener('change', function() {
        console.log('X轴选择变化:', this.value);
        checkAnalyzeButton();
    });
    yColumnSelect.addEventListener('change', function() {
        console.log('Y轴选择变化:', this.value);
        checkAnalyzeButton();
    });
});

// 主题切换
function toggleTheme() {
    const currentTheme = document.documentElement.getAttribute('data-theme');
    const newTheme = currentTheme === 'dark' ? 'light' : 'dark';
    
    document.documentElement.setAttribute('data-theme', newTheme);
    localStorage.setItem('theme', newTheme);
    updateThemeIcon(newTheme);
    
    // 更新图表主题
    updateChartsTheme();
}

function updateThemeIcon(theme) {
    const icon = themeToggle.querySelector('i');
    icon.className = theme === 'dark' ? 'fas fa-sun' : 'fas fa-moon';
}

// 文件处理
function handleFileSelect() {
    if (!fileInput.files.length) return;
    
    const file = fileInput.files[0];
    fileName.textContent = file.name;
    fileInfo.hidden = false;
    
    showLoading();
    
    const fileExtension = file.name.split('.').pop().toLowerCase();
    
    if (fileExtension === 'csv') {
        parseCSV(file);
    } else if (fileExtension === 'xlsx' || fileExtension === 'xls') {
        parseExcel(file);
    } else {
        hideLoading();
        showError('不支持的文件格式。请上传CSV或Excel文件。');
    }
}

function parseCSV(file) {
    Papa.parse(file, {
        header: true,
        dynamicTyping: true,
        skipEmptyLines: true,
        complete: (results) => {
            console.log('CSV解析结果:', results);
            if (results.errors.length > 0) {
                console.error('CSV解析错误:', results.errors);
                hideLoading();
                showError('CSV文件解析错误: ' + results.errors[0].message);
                return;
            }
            
            // 确保有数据
            if (!results.data || results.data.length === 0) {
                hideLoading();
                showError('CSV文件没有有效数据');
                return;
            }
            
            processData(results.data, results.meta.fields);
            hideLoading();
        },
        error: (error) => {
            console.error('CSV读取错误:', error);
            hideLoading();
            showError('CSV文件读取错误: ' + error.message);
        }
    });
}

function parseExcel(file) {
    const reader = new FileReader();
    
    reader.onload = (e) => {
        try {
            console.log('开始解析Excel文件');
            const data = new Uint8Array(e.target.result);
            const workbook = XLSX.read(data, { type: 'array' });
            
            console.log('工作簿名称:', workbook.SheetNames);
            
            // 读取第一个工作表
            const firstSheetName = workbook.SheetNames[0];
            const worksheet = workbook.Sheets[firstSheetName];
            
            // 转换为JSON格式
            const jsonData = XLSX.utils.sheet_to_json(worksheet, { header: 1 });
            
            console.log('Excel数据:', jsonData);
            
            if (jsonData.length < 2) {
                hideLoading();
                showError('Excel文件没有足够的数据行');
                return;
            }
            
            // 第一行作为标题
            const headers = jsonData[0];
            const rows = jsonData.slice(1).filter(row => {
                // 过滤掉完全为空的行
                return row.some(cell => cell !== undefined && cell !== null && cell !== '');
            }).map(row => {
                const obj = {};
                headers.forEach((header, index) => {
                    obj[header] = row[index];
                });
                return obj;
            });
            
            if (rows.length === 0) {
                hideLoading();
                showError('Excel文件没有有效数据行');
                return;
            }
            
            processData(rows, headers);
            hideLoading();
        } catch (error) {
            console.error('Excel解析错误:', error);
            hideLoading();
            showError('Excel文件解析错误: ' + error.message);
        }
    };
    
    reader.onerror = (error) => {
        console.error('文件读取错误:', error);
        hideLoading();
        showError('文件读取错误');
    };
    
    reader.readAsArrayBuffer(file);
}

function processData(data, columnHeaders) {
    console.log('处理数据:', data);
    console.log('列标题:', columnHeaders);
    
    // 过滤掉空行
    currentData = data.filter(row => {
        return Object.values(row).some(value => value !== null && value !== undefined && value !== '');
    });
    
    headers = columnHeaders;
    
    console.log('过滤后的数据:', currentData);
    console.log('数据行数:', currentData.length);
    
    if (currentData.length === 0) {
        hideLoading();
        showError('没有有效的数据行');
        return;
    }
    
    // 显示数据表格
    displayDataTable();
    
    // 填充列选择下拉框
    populateColumnSelects();
    
    // 显示数据部分
    dataSection.hidden = false;
    
    // 重置结果和图表部分
    resultsSection.hidden = true;
    chartsSection.hidden = true;
}

function displayDataTable() {
    // 清空表格
    tableHead.innerHTML = '';
    tableBody.innerHTML = '';
    
    // 创建表头
    const headerRow = document.createElement('tr');
    headers.forEach(header => {
        const th = document.createElement('th');
        th.textContent = header;
        headerRow.appendChild(th);
    });
    tableHead.appendChild(headerRow);
    
    // 创建表格内容（最多显示100行）
    const maxRows = Math.min(currentData.length, 100);
    for (let i = 0; i < maxRows; i++) {
        const row = document.createElement('tr');
        headers.forEach(header => {
            const td = document.createElement('td');
            const value = currentData[i][header];
            td.textContent = value !== null && value !== undefined ? value : '';
            row.appendChild(td);
        });
        tableBody.appendChild(row);
    }
    
    // 如果数据超过100行，添加提示
    if (currentData.length > 100) {
        const row = document.createElement('tr');
        const td = document.createElement('td');
        td.colSpan = headers.length;
        td.textContent = `... 还有 ${currentData.length - 100} 行数据未显示`;
        td.style.textAlign = 'center';
        td.style.fontStyle = 'italic';
        row.appendChild(td);
        tableBody.appendChild(row);
    }
}

function populateColumnSelects() {
    // 保存当前选择
    const currentXSelection = xColumnSelect.value;
    const currentYSelection = yColumnSelect.value;
    
    // 清空下拉框
    xColumnSelect.innerHTML = '<option value="">选择X轴数据列</option>';
    yColumnSelect.innerHTML = '<option value="">选择Y轴数据列</option>';
    
    // 添加列选项
    headers.forEach(header => {
        const xOption = document.createElement('option');
        xOption.value = header;
        xOption.textContent = header;
        // 如果之前选择了这个列，则设置为选中状态
        if (header === currentXSelection) {
            xOption.selected = true;
        }
        xColumnSelect.appendChild(xOption);
        
        const yOption = document.createElement('option');
        yOption.value = header;
        yOption.textContent = header;
        // 如果之前选择了这个列，则设置为选中状态
        if (header === currentYSelection) {
            yOption.selected = true;
        }
        yColumnSelect.appendChild(yOption);
    });
    
    // 强制触发change事件，确保UI状态正确更新
    const xEvent = new Event('change', { bubbles: true });
    const yEvent = new Event('change', { bubbles: true });
    xColumnSelect.dispatchEvent(xEvent);
    yColumnSelect.dispatchEvent(yEvent);
}

function checkAnalyzeButton() {
    const xColumn = xColumnSelect.value;
    const yColumn = yColumnSelect.value;
    
    const shouldDisable = !xColumn || !yColumn || xColumn === yColumn;
    
    // 只有当状态需要改变时才更新
    if (analyzeBtn.disabled !== shouldDisable) {
        analyzeBtn.disabled = shouldDisable;
        console.log('分析按钮状态更新:', shouldDisable ? '禁用' : '启用');
    }
}

function clearFile() {
    fileInput.value = '';
    fileInfo.hidden = true;
    dataSection.hidden = true;
    resultsSection.hidden = true;
    chartsSection.hidden = true;
    currentData = [];
    headers = [];
    
    // 移除回归方程卡片
    const regressionEquation = document.getElementById('regression-equation');
    if (regressionEquation) {
        regressionEquation.closest('.result-card').remove();
    }
    
    // 隐藏回归参数转换区域
    regressionInputs.hidden = true;
    newParamsDiv.hidden = true;
    
    // 销毁现有图表
    if (scatterChart) {
        scatterChart.destroy();
        scatterChart = null;
    }
    
    if (residualChart) {
        residualChart.destroy();
        residualChart = null;
    }
}

// 数据分析
function analyzeData() {
    const xColumn = xColumnSelect.value;
    const yColumn = yColumnSelect.value;
    
    if (!xColumn || !yColumn || xColumn === yColumn) {
        showError('请选择两个不同的数据列进行分析');
        return;
    }
    
    console.log('开始分析数据:', xColumn, yColumn);
    showLoading();
    
    try {
        // 提取数据
        const dataPoints = [];
        currentData.forEach(row => {
            const x = parseFloat(row[xColumn]);
            const y = parseFloat(row[yColumn]);
            
            if (!isNaN(x) && !isNaN(y)) {
                dataPoints.push({ x, y });
            }
        });
        
        console.log('有效数据点:', dataPoints.length);
        
        if (dataPoints.length < 2) {
            hideLoading();
            showError('没有足够的有效数据点进行分析');
            return;
        }
        
        // 计算统计指标
        const xValues = dataPoints.map(p => p.x);
        const yValues = dataPoints.map(p => p.y);
        
        // 转换为simple-statistics期望的格式 [[x1, y1], [x2, y2], ...]
        const regressionData = dataPoints.map(p => [p.x, p.y]);
        
        console.log('数据点示例:', dataPoints.slice(0, 5));
        console.log('回归数据格式示例:', regressionData.slice(0, 5));
        console.log('X值范围:', [Math.min(...xValues), Math.max(...xValues)]);
        console.log('Y值范围:', [Math.min(...yValues), Math.max(...yValues)]);
        
        // 计算相关性
        let correlation = 0;
        try {
            correlation = ss.sampleCorrelation(xValues, yValues);
            console.log('相关性计算成功:', correlation);
        } catch (error) {
            console.error('相关性计算错误:', error);
            correlation = 0;
        }
        
// 获取是否使用截距的选项
        const useIntercept = useInterceptCheckbox.checked;
        console.log('使用截距:', useIntercept);
        
        // 计算线性回归 - 使用正确的数据格式
        let regression = { m: 0, b: 0 };
        let regressionLine = (x) => 0;
        
        try {
            if (useIntercept) {
                // 带截距的线性回归
                regression = ss.linearRegression(regressionData);
                regressionLine = ss.linearRegressionLine(regression);
                console.log('带截距的线性回归计算成功:', regression);
            } else {
                // 不带截距的线性回归（通过原点）
                // 手动计算斜率：m = Σ(xy) / Σ(x²)
                const sumXY = regressionData.reduce((sum, [x, y]) => sum + x * y, 0);
                const sumXX = regressionData.reduce((sum, [x, y]) => sum + x * x, 0);
                
                if (sumXX === 0) {
                    throw new Error('所有X值都为零，无法计算斜率');
                }
                
                const slope = sumXY / sumXX;
                regression = { m: slope, b: 0 };
                regressionLine = (x) => slope * x;
                
                console.log('不带截距的线性回归计算成功:', regression);
            }
        } catch (error) {
            console.error('线性回归计算错误:', error);
            // 使用简单的线性回归作为后备
            const n = dataPoints.length;
            const sumX = xValues.reduce((a, b) => a + b, 0);
            const sumY = yValues.reduce((a, b) => a + b, 0);
            const sumXY = xValues.reduce((total, x, i) => total + x * yValues[i], 0);
            const sumXX = xValues.reduce((total, x) => total + x * x, 0);
            
            let slope, intercept;
            if (useIntercept) {
                slope = (n * sumXY - sumX * sumY) / (n * sumXX - sumX * sumX);
                intercept = (sumY - slope * sumX) / n;
            } else {
                // 不带截距的回归
                if (sumXX === 0) {
                    slope = 0;
                } else {
                    slope = sumXY / sumXX;
                }
                intercept = 0;
            }
            
            regression = { m: slope, b: intercept };
            regressionLine = (x) => slope * x + intercept;
            
            console.log('使用后备线性回归:', regression);
        }
        
        // 计算R方 - 使用正确的数据格式
        let rSquared = 0;
        try {
            rSquared = ss.rSquared(regressionData, regressionLine);
            console.log('R方计算成功:', rSquared);
            
            // 如果R方是NaN，使用手动计算
            if (isNaN(rSquared)) {
                console.log('R方为NaN，使用手动计算');
                const yMean = ss.mean(yValues);
                const totalSumSquares = yValues.reduce((sum, y) => sum + Math.pow(y - yMean, 2), 0);
                const residualSumSquares = dataPoints.reduce((sum, point) => {
                    const predictedY = regressionLine(point.x);
                    return sum + Math.pow(point.y - predictedY, 2);
                }, 0);
                
                rSquared = 1 - (residualSumSquares / totalSumSquares);
                console.log('手动计算的R方:', rSquared);
            }
        } catch (error) {
            console.error('R方计算错误:', error);
            rSquared = 0;
        }
        
        // 计算GRR (量具重复性与再现性)
        const grr = calculateGRR(xValues, yValues);
        
        // 计算残差
        const residuals = dataPoints.map(point => {
            const predictedY = regressionLine(point.x);
            return {
                x: point.x,
                y: point.y,
                predicted: predictedY,
                residual: point.y - predictedY
            };
        });
        
        console.log('分析结果:', { correlation, rSquared, grr, regression });
        
        // 显示结果
        displayResults(correlation, rSquared, grr, regression);
        
        // 显示回归参数转换区域
        regressionInputs.hidden = false;
        
        // 设置默认值（用户可以修改）
        oldSlopeInput.value = "1.0";
        oldInterceptInput.value = "0.0";
        
        // 创建图表
        createCharts(dataPoints, regressionLine, residuals);
        
        // 显示结果和图表部分
        resultsSection.hidden = false;
        chartsSection.hidden = false;
        
        hideLoading();
    } catch (error) {
        console.error('数据分析错误:', error);
        hideLoading();
        showError('数据分析过程中发生错误: ' + error.message);
    }
}

function calculateGRR(xValues, yValues) {
    try {
        // 简化的GRR计算
        // 实际GRR计算需要更复杂的测量系统分析，这里提供一个简化版本
        
        // 计算标准差
        const xStdDev = ss.standardDeviation(xValues);
        const yStdDev = ss.standardDeviation(yValues);
        
        // 计算变异系数
        const xMean = ss.mean(xValues);
        const yMean = ss.mean(yValues);
        
        // 避免除以零
        if (Math.abs(xMean) < 0.0001 || Math.abs(yMean) < 0.0001) {
            return 0; // 如果均值接近零，返回0
        }
        
        const xCV = xStdDev / Math.abs(xMean);
        const yCV = yStdDev / Math.abs(yMean);
        
        // 简化的GRR计算（实际应用中需要更复杂的公式）
        const grr = Math.sqrt(xCV * xCV + yCV * yCV) * 100;
        
        console.log('GRR计算:', { xStdDev, yStdDev, xMean, yMean, xCV, yCV, grr });
        
        return grr;
    } catch (error) {
        console.error('GRR计算错误:', error);
        return 0;
    }
}

function displayResults(correlation, rSquared, grr, regression) {
    // 处理可能的NaN值
    const correlationValue = isNaN(correlation) ? 0 : correlation;
    const rSquaredValue = isNaN(rSquared) ? 0 : rSquared;
    const grrValue = isNaN(grr) ? 0 : grr;
    
    document.getElementById('correlation-value').textContent = correlationValue.toFixed(4);
    document.getElementById('r-squared-value').textContent = rSquaredValue.toFixed(4);
    document.getElementById('grr-value').textContent = grrValue.toFixed(2) + '%';
    
    // 显示回归方程参数
    if (regression && !isNaN(regression.m) && !isNaN(regression.b)) {
        // 获取是否使用截距的选项
        const useIntercept = useInterceptCheckbox.checked;
        
        // 创建或更新回归方程显示
        let regressionEquation = document.getElementById('regression-equation');
        if (!regressionEquation) {
            // 如果不存在，创建一个新的结果卡片
            const resultsGrid = document.querySelector('.results-grid');
            const regressionCard = document.createElement('div');
            regressionCard.className = 'result-card';
            
            // 根据是否使用截距显示不同的方程
            let equationText, descText;
            if (useIntercept) {
                equationText = `y = ${regression.m.toFixed(4)}x + ${regression.b.toFixed(4)}`;
                descText = `斜率(m): ${regression.m.toFixed(4)}, 截距(b): ${regression.b.toFixed(4)}`;
            } else {
                equationText = `y = ${regression.m.toFixed(4)}x`;
                descText = `斜率(m): ${regression.m.toFixed(4)}, 通过原点`;
            }
            
            regressionCard.innerHTML = `
                <h3><i class="fas fa-chart-line"></i> 回归方程</h3>
                <div class="result-value" id="regression-equation">${equationText}</div>
                <div class="result-desc">${descText}</div>
            `;
            resultsGrid.appendChild(regressionCard);
        } else {
            // 如果已存在，更新内容
            let equationText, descText;
            if (useIntercept) {
                equationText = `y = ${regression.m.toFixed(4)}x + ${regression.b.toFixed(4)}`;
                descText = `斜率(m): ${regression.m.toFixed(4)}, 截距(b): ${regression.b.toFixed(4)}`;
            } else {
                equationText = `y = ${regression.m.toFixed(4)}x`;
                descText = `斜率(m): ${regression.m.toFixed(4)}, 通过原点`;
            }
            
            regressionEquation.textContent = equationText;
            regressionEquation.nextElementSibling.textContent = descText;
        }
    }
}

function createCharts(dataPoints, regressionLine, residuals) {
    try {
        console.log('创建图表');
        const isDarkTheme = document.documentElement.getAttribute('data-theme') === 'dark';
        const textColor = isDarkTheme ? '#f0f0f0' : '#333333';
        const gridColor = isDarkTheme ? '#444444' : '#dee2e6';
        
        // 销毁现有图表
        if (scatterChart) {
            scatterChart.destroy();
            scatterChart = null;
        }
        
        if (residualChart) {
            residualChart.destroy();
            residualChart = null;
        }
        
        // 创建散点图和拟合曲线
        const scatterCtx = document.getElementById('scatter-chart').getContext('2d');
        
        // 生成拟合曲线数据点
        const xMin = Math.min(...dataPoints.map(p => p.x));
        const xMax = Math.max(...dataPoints.map(p => p.x));
        const regressionData = [];
        
        console.log('生成拟合曲线数据:', { xMin, xMax });
        
        // 确保至少生成两个点
        const steps = Math.max(100, dataPoints.length * 2);
        for (let i = 0; i <= steps; i++) {
            const x = xMin + (xMax - xMin) * (i / steps);
            const y = regressionLine(x);
            
            // 检查y值是否有效
            if (!isNaN(y) && isFinite(y)) {
                regressionData.push({ x, y });
            }
        }
        
        console.log('拟合曲线数据点数量:', regressionData.length);
        if (regressionData.length > 0) {
            console.log('拟合曲线示例:', regressionData.slice(0, 3));
        }
        
        scatterChart = new Chart(scatterCtx, {
            type: 'scatter',
            data: {
                datasets: [
                    {
                        label: '数据点',
                        data: dataPoints,
                        backgroundColor: 'rgba(52, 152, 219, 0.7)',
                        borderColor: 'rgba(52, 152, 219, 1)',
                        borderWidth: 1,
                        pointRadius: 5,
                        pointHoverRadius: 7
                    },
                    {
                        label: '拟合曲线',
                        data: regressionData,
                        type: 'line',
                        backgroundColor: 'rgba(231, 76, 60, 0.2)',
                        borderColor: 'rgba(231, 76, 60, 1)',
                        borderWidth: 2,
                        pointRadius: 0,
                        fill: false,
                        tension: 0.1
                    }
                ]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                scales: {
                    x: {
                        type: 'linear',
                        position: 'bottom',
                        title: {
                            display: true,
                            text: xColumnSelect.value,
                            color: textColor
                        },
                        ticks: {
                            color: textColor
                        },
                        grid: {
                            color: gridColor
                        }
                    },
                    y: {
                        title: {
                            display: true,
                            text: yColumnSelect.value,
                            color: textColor
                        },
                        ticks: {
                            color: textColor
                        },
                        grid: {
                            color: gridColor
                        }
                    }
                },
                plugins: {
                    legend: {
                        labels: {
                            color: textColor
                        }
                    },
                    tooltip: {
                        callbacks: {
                            label: function(context) {
                                return `${context.dataset.label}: (${context.parsed.x.toFixed(2)}, ${context.parsed.y.toFixed(2)})`;
                            }
                        }
                    }
                }
            }
        });
        
        // 创建残差图
        const residualCtx = document.getElementById('residual-chart').getContext('2d');
        
        residualChart = new Chart(residualCtx, {
            type: 'scatter',
            data: {
                datasets: [
                    {
                        label: '残差',
                        data: residuals.map(r => ({ x: r.x, y: r.residual })),
                        backgroundColor: 'rgba(46, 204, 113, 0.7)',
                        borderColor: 'rgba(46, 204, 113, 1)',
                        borderWidth: 1,
                        pointRadius: 5,
                        pointHoverRadius: 7
                    },
                    {
                        label: '零线',
                        data: [{ x: xMin, y: 0 }, { x: xMax, y: 0 }],
                        type: 'line',
                        backgroundColor: 'rgba(231, 76, 60, 0.2)',
                        borderColor: 'rgba(231, 76, 60, 1)',
                        borderWidth: 2,
                        pointRadius: 0,
                        fill: false
                    }
                ]
            },
            options: {
                responsive: true,
                maintainAspectRatio: false,
                scales: {
                    x: {
                        type: 'linear',
                        position: 'bottom',
                        title: {
                            display: true,
                            text: xColumnSelect.value,
                            color: textColor
                        },
                        ticks: {
                            color: textColor
                        },
                        grid: {
                            color: gridColor
                        }
                    },
                    y: {
                        title: {
                            display: true,
                            text: '残差',
                            color: textColor
                        },
                        ticks: {
                            color: textColor
                        },
                        grid: {
                            color: gridColor
                        }
                    }
                },
                plugins: {
                    legend: {
                        labels: {
                            color: textColor
                        }
                    },
                    tooltip: {
                        callbacks: {
                            label: function(context) {
                                return `${context.dataset.label}: (${context.parsed.x.toFixed(2)}, ${context.parsed.y.toFixed(2)})`;
                            }
                        }
                    }
                }
            }
        });
        
        console.log('图表创建完成');
    } catch (error) {
        console.error('创建图表错误:', error);
        showError('创建图表时发生错误: ' + error.message);
    }
}

function updateChartsTheme() {
    // 如果图表存在，重新创建以应用新主题
    if (scatterChart || residualChart) {
        // 只有在有数据时才重新分析
        if (xColumnSelect.value && yColumnSelect.value && currentData.length > 0) {
            analyzeData();
        }
    }
}

// 辅助函数
function showLoading() {
    //loadingOverlay.hidden = false;
}

function hideLoading() {
    //loadingOverlay.hidden = true;
}

function showError(message) {
    // 创建一个临时的错误提示
    const errorDiv = document.createElement('div');
    errorDiv.className = 'error-message';
    errorDiv.textContent = message;
    errorDiv.style.position = 'fixed';
    errorDiv.style.top = '20px';
    errorDiv.style.left = '50%';
    errorDiv.style.transform = 'translateX(-50%)';
    errorDiv.style.backgroundColor = 'rgba(231, 76, 60, 0.9)';
    errorDiv.style.color = 'white';
    errorDiv.style.padding = '15px 25px';
    errorDiv.style.borderRadius = '5px';
    errorDiv.style.boxShadow = '0 4px 8px rgba(0, 0, 0, 0.2)';
    errorDiv.style.zIndex = '2000';
    errorDiv.style.maxWidth = '80%';
    errorDiv.style.textAlign = 'center';
    
    document.body.appendChild(errorDiv);
    
    // 3秒后自动移除
    setTimeout(() => {
        if (errorDiv.parentNode) {
            errorDiv.parentNode.removeChild(errorDiv);
        }
    }, 3000);
}

// 计算新的回归参数
function calculateNewRegressionParams() {
    try {
        // 获取旧参数（测量值 = 旧斜率 × 原始值 + 旧截距）
        const oldSlope = parseFloat(oldSlopeInput.value);
        const oldIntercept = parseFloat(oldInterceptInput.value);
        
        // 获取当前计算的回归参数（标准值 = 新斜率 × 测量值 + 新截距）
        const regressionEquation = document.querySelector('#regression-equation').textContent;
        let newSlope, newIntercept;
        
        if (regressionEquation.includes('+')) {
            // 带截距的情况: y = mx + b
            newSlope = parseFloat(regressionEquation.match(/y = ([\d.-]+)x/)[1]);
            newIntercept = parseFloat(regressionEquation.match(/x \+ ([\d.-]+)/)[1]);
        } else {
            // 不带截距的情况: y = mx
            newSlope = parseFloat(regressionEquation.match(/y = ([\d.-]+)x/)[1]);
            newIntercept = 0;
        }
        
        // 计算标准值与原始值之间的关系
        // 标准值 = 新斜率 × 测量值 + 新截距
        // 测量值 = 旧斜率 × 原始值 + 旧截距
        // 代入得: 标准值 = 新斜率 × (旧斜率 × 原始值 + 旧截距) + 新截距
        // 展开得: 标准值 = (新斜率 × 旧斜率) × 原始值 + (新斜率 × 旧截距 + 新截距)
        
        const calculatedSlope = newSlope * oldSlope;
        const calculatedIntercept = newSlope * oldIntercept + newIntercept;
        
        // 显示计算结果
        calculatedSlopeSpan.textContent = calculatedSlope.toFixed(4);
        calculatedInterceptSpan.textContent = calculatedIntercept.toFixed(4);
        finalSlopeSpan.textContent = calculatedSlope.toFixed(4);
        finalInterceptSpan.textContent = calculatedIntercept.toFixed(4);
        
        // 显示新参数区域
        newParamsDiv.hidden = false;
        
        console.log('计算回归参数转换:', {
            oldSlope,
            oldIntercept,
            newSlope,
            newIntercept,
            calculatedSlope,
            calculatedIntercept
        });
    } catch (error) {
        console.error('计算回归参数转换错误:', error);
        showError('计算回归参数转换时发生错误: ' + error.message);
    }
}