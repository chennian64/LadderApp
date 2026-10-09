using System;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using System.Windows.Forms.VisualStyles;

namespace Inovance.InoPro.InoControls;

[Designer(typeof(HeadlineGroupBoxDesigner))]
[DefaultProperty("Text")]
[ToolboxBitmap(typeof(GroupBox))]
public class HeadlineGroupBox : Panel
{
	private bool _bCollapsed;

	private bool _bCollapsible;

	private bool _bFocusRectancleEntered;

	private Font _HeaderFont;

	private SizeF _HeaderTextSize;

	private int _iCollapsedHeight;

	private int _iExpandedHeight;

	private DoubleBufferedPanel _pnlHeader;

	private Rectangle _rFocusRectangle;

	private string _stHeaderTooltip;

	private string _stText;

	private Timer _TooltipTimer;

	private ToolTip _ttHeaderTooltip;

	private IContainer components;

	public static Font s_HeaderDefaultFont = new Font("Tahoma", 9f, FontStyle.Bold, GraphicsUnit.Point, 0);

	private readonly int s_DefaultSpace = 4;

	[DefaultValue(false)]
	[Description("Collapses the control when set to true")]
	[Category("Appearance")]
	public bool Collapsed
	{
		get
		{
			return _bCollapsed;
		}
		set
		{
			if (_bCollapsed != value)
			{
				if (value)
				{
					Collapse();
				}
				else
				{
					Expand();
				}
				Refresh();
			}
		}
	}

	[Description("Specifies if the panel should be collapsible.")]
	[Category("Appearance")]
	[DefaultValue(false)]
	public bool Collapsible
	{
		get
		{
			return _bCollapsible;
		}
		set
		{
			_bCollapsible = value;
			SetStyle(ControlStyles.Selectable, _bCollapsible);
			Invalidate(_pnlHeader.DisplayRectangle);
		}
	}

	public override Rectangle DisplayRectangle
	{
		get
		{
			int num = base.Height - _pnlHeader.Height;
			Rectangle displayRectangle = base.DisplayRectangle;
			displayRectangle.Height = num;
			int num2 = displayRectangle.Location.Y + _pnlHeader.Height;
			displayRectangle.Location = new Point(displayRectangle.X, num2);
			return displayRectangle;
		}
	}

	[Browsable(false)]
	public int ExpandedHeight
	{
		get
		{
			return _iExpandedHeight;
		}
		set
		{
			_iExpandedHeight = value;
		}
	}

	public Font HeaderFont
	{
		get
		{
			if (_HeaderFont != null)
			{
				return _HeaderFont;
			}
			return s_HeaderDefaultFont;
		}
		set
		{
			_HeaderFont = value;
			OnHeaderTextChanged();
			Refresh();
		}
	}

	[Category("Appearance")]
	[Description("Specifies the tooltip text to be shown on header text.")]
	public string HeaderTooltip
	{
		get
		{
			return _stHeaderTooltip;
		}
		set
		{
			_stHeaderTooltip = value;
		}
	}

	[Category("Appearance")]
	[Description("Specifies the header tooltip AutoPopDelay.")]
	[DefaultValue(5000)]
	public int HeaderTooltipAutoPopDelay
	{
		get
		{
			return _ttHeaderTooltip.AutoPopDelay;
		}
		set
		{
			_ttHeaderTooltip.AutoPopDelay = value;
		}
	}

	[Category("Appearance")]
	[Description("Specifies the header tooltip delay.")]
	[DefaultValue(500)]
	public int HeaderTooltipDelay
	{
		get
		{
			return _ttHeaderTooltip.InitialDelay;
		}
		set
		{
			_ttHeaderTooltip.InitialDelay = value;
		}
	}

	private bool MouseInFocusRectangle
	{
		get
		{
			_ = _rFocusRectangle;
			return _pnlHeader.ClientRectangle.Contains(PointToClient(Control.MousePosition));
		}
	}

	protected override bool ScaleChildren => false;

	[Category("Appearance")]
	[Description("Text to show in panel's header")]
	[Browsable(true)]
	public override string Text
	{
		get
		{
			return _stText;
		}
		set
		{
			_stText = value;
			OnHeaderTextChanged();
			Refresh();
		}
	}

	public event EventHandler AfterCollapse;

	public event EventHandler AfterExpand;

	public HeadlineGroupBox()
	{
		InitializeComponent();
		SetStyle(ControlStyles.Selectable, _bCollapsible);
		if (!Collapsed)
		{
			_iExpandedHeight = base.Height;
		}
		_iCollapsedHeight = _pnlHeader.Height;
		SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, value: true);
		Text = base.Name;
	}

	private void _pnlHeader_Click(object sender, EventArgs e)
	{
		if (MouseInFocusRectangle)
		{
			OnFocusRectancleClick();
		}
	}

	private void _pnlHeader_MouseEnter(object sender, EventArgs e)
	{
		OnHeaderMouseEvent();
	}

	private void _pnlHeader_MouseHover(object sender, EventArgs e)
	{
		if (!string.IsNullOrWhiteSpace(_stHeaderTooltip) && !_TooltipTimer.Enabled)
		{
			_TooltipTimer.Interval = _ttHeaderTooltip.InitialDelay;
			_TooltipTimer.Enabled = true;
		}
	}

	private void _pnlHeader_MouseLeave(object sender, EventArgs e)
	{
		OnHeaderMouseEvent();
	}

	private void _pnlHeader_MouseMove(object sender, MouseEventArgs e)
	{
		OnHeaderMouseEvent();
	}

	private void _pnlHeader_SizeChanged(object sender, EventArgs e)
	{
		_iCollapsedHeight = _pnlHeader.Height;
		if (Collapsed)
		{
			base.Height = _pnlHeader.Height;
		}
	}

	private void _ToolTipTimer_Tick(object sender, EventArgs e)
	{
		_TooltipTimer.Enabled = false;
		if (MouseInFocusRectangle)
		{
			_ = _rFocusRectangle;
			if (_ttHeaderTooltip.AutoPopDelay > 0)
			{
				_ttHeaderTooltip.Show(_stHeaderTooltip, _pnlHeader, _rFocusRectangle.X + _rFocusRectangle.Width, 0, _ttHeaderTooltip.AutoPopDelay);
			}
			else
			{
				_ttHeaderTooltip.Show(_stHeaderTooltip, _pnlHeader, _rFocusRectangle.X + _rFocusRectangle.Width, 0);
			}
		}
	}

	private void Collapse()
	{
		if (!_bCollapsed)
		{
			_bCollapsed = true;
			_iExpandedHeight = base.Height;
			base.Height = _iCollapsedHeight;
			if (base.ContainsFocus)
			{
				Select();
			}
			Invalidate();
			OnAfterCollapse(EventArgs.Empty);
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private int DrawCollapseIcon(Graphics g, int iHeight, int xOffset, int yOffset)
	{
		Point[] array = new Point[3]
		{
			new Point(0, iHeight),
			new Point(-iHeight, 0),
			new Point(iHeight, 0)
		};
		Matrix matrix = new Matrix();
		if (_bCollapsed)
		{
			matrix.RotateAt(-90f, new PointF(0f, 0f), MatrixOrder.Append);
		}
		else
		{
			matrix.RotateAt(-45f, new PointF(0f, 0f), MatrixOrder.Append);
		}
		float num = (float)Math.Sqrt(Math.Pow(iHeight, 2.0) + Math.Pow(iHeight / 2, 2.0));
		matrix.Translate(Math.Max(xOffset, num), Math.Max(num, yOffset), MatrixOrder.Append);
		matrix.TransformPoints(array);
		if (MouseInFocusRectangle)
		{
			g.DrawPolygon(SystemPens.MenuHighlight, array);
			g.FillPolygon(SystemBrushes.MenuHighlight, array);
		}
		else
		{
			g.DrawPolygon(SystemPens.WindowFrame, array);
			g.FillPolygon(SystemBrushes.WindowFrame, array);
		}
		return (int)Math.Ceiling(num);
	}

	private void DrawHeader(PaintEventArgs e)
	{
		Rectangle clientRectangle = _pnlHeader.ClientRectangle;
		Graphics graphics = e.Graphics;
		DrawBackgroud(graphics, clientRectangle);
		int num = 10;
		int num2 = 0;
		int num3 = 7;
		int yOffset = num3 / 2;
		if (_HeaderTextSize.Height > 0f)
		{
			yOffset = (int)_HeaderTextSize.Height / 2 + s_DefaultSpace;
		}
		graphics.SmoothingMode = SmoothingMode.AntiAlias;
		if (_bCollapsible)
		{
			num2 += DrawCollapseIcon(graphics, num3, num2, yOffset);
			num2 += num;
		}
		if (!string.IsNullOrEmpty(Text))
		{
			if (MouseInFocusRectangle && Collapsible)
			{
				graphics.DrawString(Text, HeaderFont, SystemBrushes.MenuHighlight, num2, s_DefaultSpace);
			}
			else
			{
				graphics.DrawString(Text, HeaderFont, SystemBrushes.InactiveCaptionText, num2, s_DefaultSpace);
			}
			num2 += (int)_HeaderTextSize.Width + num;
		}
		_rFocusRectangle = new Rectangle(0, 0, num2, (int)_HeaderTextSize.Height + s_DefaultSpace);
		if (_bCollapsible && Focused && ShowFocusCues)
		{
			ControlPaint.DrawFocusRectangle(graphics, _rFocusRectangle);
		}
	}

	private void DrawBackgroud(Graphics g, Rectangle clientRectangle)
	{
		if (Application.RenderWithVisualStyles)
		{
			new VisualStyleRenderer(VisualStyleElement.Button.PushButton.Normal).DrawBackground(g, Rectangle.Round(clientRectangle));
		}
		else
		{
			ControlPaint.DrawButton(g, clientRectangle, ButtonState.Normal);
		}
	}

	private void Expand()
	{
		if (_bCollapsed)
		{
			_bCollapsed = false;
			base.Height = _iExpandedHeight;
			Invalidate();
			OnAfterExpand(EventArgs.Empty);
		}
	}

	public static Control GetHighestTabIndexControl(Control ctrl)
	{
		Control control = ctrl;
		while (true)
		{
			Control nextControl = ctrl.GetNextControl(control, forward: true);
			if (nextControl == null)
			{
				break;
			}
			control = nextControl;
		}
		return control;
	}

	public static Control GetRootControl(Control ctrl)
	{
		if (ctrl.Parent != null)
		{
			return GetRootControl(ctrl.Parent);
		}
		return ctrl;
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		this._ttHeaderTooltip = new System.Windows.Forms.ToolTip(this.components);
		this._TooltipTimer = new System.Windows.Forms.Timer(this.components);
		this._pnlHeader = new Inovance.InoPro.InoControls.DoubleBufferedPanel();
		base.SuspendLayout();
		this._TooltipTimer.Interval = 1;
		this._TooltipTimer.Tick += new System.EventHandler(_ToolTipTimer_Tick);
		this._pnlHeader.Anchor = System.Windows.Forms.AnchorStyles.Top | System.Windows.Forms.AnchorStyles.Left | System.Windows.Forms.AnchorStyles.Right;
		this._pnlHeader.BackColor = System.Drawing.Color.Transparent;
		this._pnlHeader.Location = new System.Drawing.Point(0, 0);
		this._pnlHeader.Margin = new System.Windows.Forms.Padding(0);
		this._pnlHeader.Name = "_pnlHeader";
		this._pnlHeader.Size = new System.Drawing.Size(249, 40);
		this._pnlHeader.TabIndex = 0;
		this._pnlHeader.SizeChanged += new System.EventHandler(_pnlHeader_SizeChanged);
		this._pnlHeader.Click += new System.EventHandler(_pnlHeader_Click);
		this._pnlHeader.MouseEnter += new System.EventHandler(_pnlHeader_MouseEnter);
		this._pnlHeader.MouseLeave += new System.EventHandler(_pnlHeader_MouseLeave);
		this._pnlHeader.MouseHover += new System.EventHandler(_pnlHeader_MouseHover);
		this._pnlHeader.MouseMove += new System.Windows.Forms.MouseEventHandler(_pnlHeader_MouseMove);
		this.BackColor = System.Drawing.Color.Transparent;
		base.Controls.Add(this._pnlHeader);
		this.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.Size = new System.Drawing.Size(250, 150);
		base.Enter += new System.EventHandler(LineSeparatorPanel_Enter);
		base.ResumeLayout(false);
	}

	private void LineSeparatorPanel_Enter(object sender, EventArgs e)
	{
		if (Collapsed)
		{
			Focus();
		}
	}

	protected virtual void OnAfterCollapse(EventArgs e)
	{
		if (this.AfterCollapse != null)
		{
			this.AfterCollapse(this, e);
		}
	}

	protected virtual void OnAfterExpand(EventArgs e)
	{
		if (this.AfterExpand != null)
		{
			this.AfterExpand(this, e);
		}
	}

	private void OnFocusRectancleClick()
	{
		if (_bCollapsible)
		{
			Collapsed = !Collapsed;
		}
		_TooltipTimer.Enabled = false;
		_ttHeaderTooltip.Hide(_pnlHeader);
	}

	private void OnFocusRectancleEnter()
	{
		_bFocusRectancleEntered = true;
		if (Collapsible)
		{
			Cursor = Cursors.Hand;
		}
		Invalidate(_rFocusRectangle);
		Update();
	}

	private void OnFocusRectangleLeave()
	{
		_bFocusRectancleEntered = false;
		Cursor = Cursors.Arrow;
		_TooltipTimer.Enabled = false;
		_ttHeaderTooltip.Hide(_pnlHeader);
		Invalidate(_pnlHeader.ClientRectangle);
		Update();
	}

	private void OnHeaderMouseEvent()
	{
		if (MouseInFocusRectangle && !_bFocusRectancleEntered)
		{
			OnFocusRectancleEnter();
		}
		else if (!MouseInFocusRectangle && _bFocusRectancleEntered)
		{
			OnFocusRectangleLeave();
		}
	}

	private void OnHeaderTextChanged()
	{
		if (!string.IsNullOrEmpty(_stText))
		{
			_HeaderTextSize = System.Windows.Forms.TextRenderer.MeasureText(_stText, HeaderFont);
			_pnlHeader.Height = (int)Math.Ceiling(_HeaderTextSize.Height) + s_DefaultSpace * 2;
			if (_bCollapsed)
			{
				base.Height = _pnlHeader.Height;
			}
			else
			{
				base.Height = Math.Max(_pnlHeader.Height, base.Height);
			}
		}
		else
		{
			_HeaderTextSize = default(SizeF);
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		DrawHeader(e);
	}

	protected override void OnResize(EventArgs eventargs)
	{
		base.OnResize(eventargs);
		_pnlHeader.Width = base.Width;
		if (!Collapsed)
		{
			_iExpandedHeight = base.Height;
		}
		Invalidate();
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		_pnlHeader.Width = base.Width;
		if (!Collapsed)
		{
			_iExpandedHeight = base.Height;
		}
		Invalidate();
	}

	protected override bool ProcessDialogKey(Keys keyData)
	{
		if (Focused)
		{
			if ((keyData == Keys.Left && !Collapsed) || (keyData == Keys.Right && Collapsed) || keyData == Keys.Space)
			{
				OnFocusRectancleClick();
				return false;
			}
			if (keyData == Keys.Tab && _bCollapsed)
			{
				Control highestTabIndexControl = GetHighestTabIndexControl(this);
				GetRootControl(highestTabIndexControl).SelectNextControl(highestTabIndexControl, forward: true, tabStopOnly: true, nested: true, wrap: true);
				return true;
			}
		}
		return base.ProcessDialogKey(keyData);
	}

	public void ResetHeaderFont()
	{
		HeaderFont = null;
	}

	protected override void ScaleControl(SizeF factor, BoundsSpecified specified)
	{
		if ((specified & BoundsSpecified.Height) != 0)
		{
			_iExpandedHeight = (int)((float)_iExpandedHeight * factor.Height);
			_iCollapsedHeight = (int)((float)_iCollapsedHeight * factor.Height);
		}
		base.ScaleControl(factor, specified);
		foreach (Control control in base.Controls)
		{
			if (control != _pnlHeader)
			{
				control.Scale(factor);
			}
		}
	}

	protected override void SetBoundsCore(int x, int y, int width, int height, BoundsSpecified specified)
	{
		if (Collapsed && _iCollapsedHeight > 0)
		{
			height = _iCollapsedHeight;
		}
		base.SetBoundsCore(x, y, width, height, specified);
	}

	public bool ShouldSerializeHeaderFont()
	{
		return _HeaderFont != null;
	}

	protected override void WndProc(ref Message m)
	{
		if (base.IsDisposed)
		{
			return;
		}
		if (_bCollapsible)
		{
			if (m.Msg == 7)
			{
				DefWndProc(ref m);
				Invalidate();
				return;
			}
			if (m.Msg == 8)
			{
				DefWndProc(ref m);
				Invalidate();
				return;
			}
		}
		base.WndProc(ref m);
	}
}
