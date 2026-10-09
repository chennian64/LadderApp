using System;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class VerticalTabControl : TabControl
{
	private bool _bAutoLocation = true;

	private bool _bAutoMargin = true;

	private bool _bShowIcons;

	private Bitmap _errorProviderBitmap;

	private int _hotTrackTab = -1;

	private int _iconMargin = 10;

	private Color _markerColor = SystemColors.Highlight;

	private int _markerWidth = 3;

	private int _minWidth = 500;

	private SolidBrush _separatorBrush = new SolidBrush(Color.White);

	private Color _tabPageBackColor = Color.White;

	private int _tabPageHeight = 35;

	private int _tabPageWidth = 200;

	private int _textMargin = 5;

	private int _triangleHeight = 40;

	private int _triangleMaxX;

	private int _triangleOffset = 10;

	private int _triangleStartY;

	private IContainer components;

	[Category("Behavior")]
	[DefaultValue(true)]
	public bool AutoLocation
	{
		get
		{
			return _bAutoLocation;
		}
		set
		{
			_bAutoLocation = value;
		}
	}

	[Category("Behavior")]
	[DefaultValue(true)]
	public bool AutoMargin
	{
		get
		{
			return _bAutoMargin;
		}
		set
		{
			_bAutoMargin = value;
		}
	}

	[Category("Appearance")]
	public Color MarkerColor
	{
		get
		{
			return _markerColor;
		}
		set
		{
			_markerColor = value;
		}
	}

	[Category("Appearance")]
	[DefaultValue(typeof(Color), "White")]
	public Color SeparatorColor
	{
		get
		{
			return _separatorBrush.Color;
		}
		set
		{
			_separatorBrush.Color = value;
		}
	}

	[Category("Appearance")]
	[DefaultValue(false)]
	public bool ShowIcons
	{
		get
		{
			return _bShowIcons;
		}
		set
		{
			_bShowIcons = value;
			if (_bShowIcons)
			{
				_markerWidth = 36;
			}
			else
			{
				_markerWidth = 3;
			}
		}
	}

	[Category("Appearance")]
	[DefaultValue(typeof(Color), "White")]
	public Color TabPageBackColor
	{
		get
		{
			return _tabPageBackColor;
		}
		set
		{
			_tabPageBackColor = value;
		}
	}

	public VerticalTabControl()
	{
		InitializeComponent();
		Dock = DockStyle.None;
		base.ItemSize = new Size(_tabPageHeight, _tabPageWidth);
		Anchor = AnchorStyles.Top | AnchorStyles.Bottom | AnchorStyles.Left | AnchorStyles.Right;
		if (AutoMargin)
		{
			base.Margin = new Padding(5);
		}
		if (AutoLocation)
		{
			base.Location = new Point(5, 5);
		}
		SetStyle(ControlStyles.UserPaint, value: true);
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.ResizeRedraw, value: true);
		SetStyle(ControlStyles.SupportsTransparentBackColor, value: true);
		SetMinimumSize();
		ErrorProvider errorProvider = new ErrorProvider();
		_errorProviderBitmap = errorProvider.Icon.ToBitmap();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
			_separatorBrush.Dispose();
			_errorProviderBitmap.Dispose();
		}
		base.Dispose(disposing);
	}

	internal void DrawControl(Graphics g)
	{
		if (!base.Visible || base.TabPages.Count == 0)
		{
			return;
		}
		DrawFrame(g);
		DrawTabArea(g);
		int num = 0;
		foreach (TabPage tabPage in base.TabPages)
		{
			DrawTab(g, tabPage, num);
			num++;
		}
	}

	private void DrawErrorProvider(Graphics g, TabPage tabPage, int nIndex)
	{
		if (tabPage is VerticalTabPage { VerticalTabPageBehavior: not null } verticalTabPage)
		{
			Rectangle tabRect = GetTabRect(nIndex);
			Rectangle rect = new Rectangle(tabRect.X + _tabPageWidth - _errorProviderBitmap.Width - 8, tabRect.Y + 1, _errorProviderBitmap.Width, _errorProviderBitmap.Height);
			_ = _iconMargin;
			_ = _errorProviderBitmap.Width;
			rect.Y += (tabRect.Height - _errorProviderBitmap.Height) / 2;
			if (verticalTabPage.BlinkErrorProvider)
			{
				g.DrawImage(_errorProviderBitmap, rect);
				return;
			}
			SolidBrush solidBrush = new SolidBrush(GetTabPageColor(tabPage, nIndex));
			g.FillRectangle(solidBrush, rect);
			solidBrush.Dispose();
		}
	}

	internal void DrawFrame(Graphics g)
	{
		Rectangle clientRectangle = base.ClientRectangle;
		clientRectangle.X++;
		clientRectangle.Width -= 2;
		clientRectangle.Height--;
		Pen pen = new Pen(SystemColors.ControlDark);
		g.DrawRectangle(pen, clientRectangle);
		if (_bShowIcons)
		{
			Rectangle rect = new Rectangle(2, _triangleStartY + 1, _markerWidth, _triangleStartY + clientRectangle.Height - 1);
			SolidBrush solidBrush = new SolidBrush(_markerColor);
			g.FillRectangle(solidBrush, rect);
			solidBrush.Dispose();
		}
		SmoothingMode smoothingMode = g.SmoothingMode;
		g.SmoothingMode = SmoothingMode.HighQuality;
		Point[] points = new Point[4]
		{
			new Point(-1, _triangleStartY + _triangleOffset),
			new Point(-1, _triangleStartY + clientRectangle.Height),
			new Point(_triangleMaxX - 2, _triangleStartY + clientRectangle.Height),
			new Point(_triangleMaxX - 2, _triangleStartY + _triangleHeight)
		};
		g.FillPolygon(Brushes.White, points);
		g.DrawLine(pen, new Point(1, _triangleStartY + _triangleOffset), new Point(_triangleMaxX - 2, _triangleStartY + _triangleHeight));
		g.DrawLine(pen, new Point(_triangleMaxX - 2, _triangleStartY + clientRectangle.Height), new Point(_triangleMaxX - 2, _triangleStartY + _triangleHeight));
		g.SmoothingMode = smoothingMode;
		pen.Dispose();
	}

	private void DrawIcon(Graphics g, TabPage tabPage, int nIndex)
	{
		if (tabPage.ImageIndex >= 0 && base.ImageList != null && base.ImageList.Images[tabPage.ImageIndex] != null)
		{
			Image image = base.ImageList.Images[tabPage.ImageIndex];
			Rectangle tabRect = GetTabRect(nIndex);
			Rectangle rect = new Rectangle(tabRect.X + _iconMargin, tabRect.Y + 1, image.Width, image.Height);
			_ = _iconMargin;
			_ = image.Width;
			rect.Y += (tabRect.Height - image.Height) / 2;
			g.DrawImage(image, rect);
			image.Dispose();
		}
	}

	private void DrawSeparator(Graphics g, TabPage tabPage, int nIndex)
	{
		Rectangle tabRect = GetTabRect(nIndex);
		Pen pen = new Pen(_separatorBrush);
		Point pt = new Point(tabRect.X, tabRect.Bottom);
		Point pt2 = new Point(tabRect.Width - 25, tabRect.Bottom);
		if (!_bShowIcons)
		{
			pt.X += 25;
		}
		g.DrawLine(pen, pt, pt2);
		pen.Dispose();
	}

	internal void DrawTab(Graphics g, TabPage tabPage, int nIndex)
	{
		Rectangle tabRect = GetTabRect(nIndex);
		Rectangle rect = new Rectangle(tabRect.X, tabRect.Y, _markerWidth, tabRect.Height);
		Rectangle tabRect2 = GetTabRect(nIndex);
		tabRect2.Inflate(-(_markerWidth + _textMargin), 0);
		Brush brush = new SolidBrush(tabPage.ForeColor);
		Color tabPageColor = GetTabPageColor(tabPage, nIndex);
		SolidBrush solidBrush = new SolidBrush(tabPageColor);
		SolidBrush solidBrush2 = new SolidBrush(GetMarkerColor(tabPage, nIndex));
		Pen pen = new Pen(SystemColors.ControlDark);
		if (base.SelectedIndex == nIndex)
		{
			g.FillRectangle(solidBrush, tabRect);
			g.FillRectangle(solidBrush2, rect);
			g.DrawLine(pen, new Point(tabRect.Left, tabRect.Top), new Point(tabRect.Right, tabRect.Top));
			g.DrawLine(pen, new Point(tabRect.Left, tabRect.Bottom), new Point(tabRect.Right, tabRect.Bottom));
			pen.Color = tabPageColor;
			g.DrawLine(pen, new Point(tabRect.Right, tabRect.Top + 1), new Point(tabRect.Right, tabRect.Bottom - 1));
		}
		else if (_hotTrackTab == nIndex)
		{
			tabRect.Inflate(0, -1);
			rect.Inflate(0, -1);
			g.FillRectangle(solidBrush, tabRect);
			g.FillRectangle(solidBrush2, rect);
			g.DrawLine(pen, new Point(tabRect.Left, tabRect.Top), new Point(tabRect.Right, tabRect.Top));
			g.DrawLine(pen, new Point(tabRect.Left, tabRect.Bottom), new Point(tabRect.Right, tabRect.Bottom));
			DrawSeparator(g, tabPage, nIndex);
		}
		else
		{
			if (nIndex > 0)
			{
				tabRect.Height--;
				tabRect.Y++;
				rect.Y++;
				if (!_bShowIcons)
				{
					rect.Height--;
				}
			}
			g.FillRectangle(solidBrush, tabRect);
			g.FillRectangle(solidBrush2, rect);
			DrawSeparator(g, tabPage, nIndex);
		}
		if (_bShowIcons)
		{
			DrawIcon(g, tabPage, nIndex);
		}
		if (tabPage is VerticalTabPage && (tabPage as VerticalTabPage).VerticalTabPageBehavior != null && !(tabPage as VerticalTabPage).VerticalTabPageBehavior.ErrorText.Equals(string.Empty))
		{
			DrawErrorProvider(g, tabPage, nIndex);
			tabRect2.Width -= 24;
		}
		StringFormat stringFormat = new StringFormat
		{
			Alignment = StringAlignment.Near,
			LineAlignment = StringAlignment.Center
		};
		g.DrawString(tabPage.Text, tabPage.Font, brush, tabRect2, new StringFormat(stringFormat));
		brush.Dispose();
		solidBrush.Dispose();
		solidBrush2.Dispose();
		pen.Dispose();
		stringFormat.Dispose();
	}

	internal void DrawTabArea(Graphics g)
	{
		Rectangle displayRectangle = DisplayRectangle;
		int num = SystemInformation.Border3DSize.Width;
		displayRectangle.Inflate(num, num);
		displayRectangle.Width--;
		displayRectangle.Height--;
		Color color = _tabPageBackColor;
		if (base.SelectedTab is VerticalTabPage && (base.SelectedTab as VerticalTabPage).VerticalTabPageAppearance != null && !(base.SelectedTab as VerticalTabPage).VerticalTabPageAppearance.BackgroundColor.IsEmpty)
		{
			color = (base.SelectedTab as VerticalTabPage).VerticalTabPageAppearance.BackgroundColor;
		}
		SolidBrush solidBrush = new SolidBrush(color);
		g.FillRectangle(solidBrush, displayRectangle);
		Pen pen = new Pen(SystemColors.ControlDark);
		g.DrawRectangle(pen, displayRectangle);
		solidBrush.Dispose();
		pen.Dispose();
	}

	private Color GetMarkerColor(TabPage tabPage, int nIndex)
	{
		Color color = _markerColor;
		if (tabPage is VerticalTabPage && (tabPage as VerticalTabPage).VerticalTabPageAppearance != null && !(tabPage as VerticalTabPage).VerticalTabPageAppearance.MarkerColor.IsEmpty)
		{
			color = (tabPage as VerticalTabPage).VerticalTabPageAppearance.MarkerColor;
		}
		if (nIndex != base.SelectedIndex && nIndex != _hotTrackTab)
		{
			color = ControlPaint.LightLight(color);
		}
		return color;
	}

	private int GetTabIndex(TabPage tabPage)
	{
		int num = 0;
		foreach (TabPage tabPage2 in base.TabPages)
		{
			if (tabPage == tabPage2)
			{
				return num;
			}
			num++;
		}
		return num;
	}

	private Color GetTabPageColor(TabPage tabPage, int nIndex)
	{
		Color result = _tabPageBackColor;
		if (nIndex == base.SelectedIndex || nIndex == _hotTrackTab)
		{
			if (tabPage is VerticalTabPage && (tabPage as VerticalTabPage).VerticalTabPageAppearance != null && !(tabPage as VerticalTabPage).VerticalTabPageAppearance.BackgroundColor.IsEmpty)
			{
				result = (tabPage as VerticalTabPage).VerticalTabPageAppearance.BackgroundColor;
			}
			return result;
		}
		return SystemColors.Control;
	}

	private int GetTabUnderCursor()
	{
		Point pt = PointToClient(Cursor.Position);
		for (int i = 0; i < base.TabPages.Count; i++)
		{
			if (GetTabRect(i).Contains(pt))
			{
				return i;
			}
		}
		return -1;
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		this.components = new System.ComponentModel.Container();
		base.Name = "VerticalTabPage";
		base.Size = new System.Drawing.Size(372, 322);
		base.ResumeLayout(false);
		base.DrawMode = System.Windows.Forms.TabDrawMode.OwnerDrawFixed;
		base.HotTrack = true;
		base.Multiline = true;
		base.SelectedIndex = 0;
		base.SizeMode = System.Windows.Forms.TabSizeMode.Fixed;
		base.Alignment = System.Windows.Forms.TabAlignment.Left;
		base.ShowToolTips = true;
	}

	protected override void OnControlAdded(ControlEventArgs e)
	{
		base.OnControlAdded(e);
		SetMinimumSize();
		UpdateFrameCoordinates();
		if (e.Control is VerticalTabPage)
		{
			if ((e.Control as VerticalTabPage).VerticalTabPageBehavior != null)
			{
				(e.Control as VerticalTabPage).RefreshTabPage += RefreshTabPage;
			}
			e.Control.BackColor = _tabPageBackColor;
			if ((e.Control as VerticalTabPage).VerticalTabPageAppearance != null)
			{
				(e.Control as VerticalTabPage).ToolTipText = (e.Control as VerticalTabPage).VerticalTabPageAppearance.ToolTipText;
				if (!(e.Control as VerticalTabPage).VerticalTabPageAppearance.BackgroundColor.IsEmpty)
				{
					e.Control.BackColor = (e.Control as VerticalTabPage).VerticalTabPageAppearance.BackgroundColor;
				}
			}
		}
		else if (e.Control is TabPage)
		{
			e.Control.BackColor = _tabPageBackColor;
		}
	}

	protected override void OnControlRemoved(ControlEventArgs e)
	{
		base.OnControlRemoved(e);
		SetMinimumSize();
		UpdateFrameCoordinates();
		if (e.Control is VerticalTabPage && (e.Control as VerticalTabPage).VerticalTabPageBehavior != null)
		{
			(e.Control as VerticalTabPage).RefreshTabPage -= RefreshTabPage;
		}
	}

	protected override void OnMouseEnter(EventArgs e)
	{
		base.OnMouseEnter(e);
		UpdateHotTrack();
	}

	protected override void OnMouseLeave(EventArgs e)
	{
		base.OnMouseLeave(e);
		UpdateHotTrack();
	}

	protected override void OnMouseMove(MouseEventArgs e)
	{
		base.OnMouseMove(e);
		UpdateHotTrack();
	}

	protected override void OnPaint(PaintEventArgs pe)
	{
		base.OnPaint(pe);
		DrawControl(pe.Graphics);
	}

	protected override void OnSelectedIndexChanged(EventArgs e)
	{
		base.OnSelectedIndexChanged(e);
		Refresh();
	}

	private void RefreshTabPage(object sender, BehaviorEventArgs e)
	{
		if (!(sender is VerticalTabPage { VerticalTabPageBehavior: not null } verticalTabPage))
		{
			return;
		}
		try
		{
			int nIndex = GetTabIndex(verticalTabPage);
			Graphics graphics = CreateGraphics();
			DrawErrorProvider(graphics, verticalTabPage, nIndex);
			if (!verticalTabPage.VerticalTabPageBehavior.ErrorText.Equals(string.Empty))
			{
				verticalTabPage.ToolTipText = verticalTabPage.VerticalTabPageBehavior.ErrorText;
			}
			else if (verticalTabPage.VerticalTabPageAppearance != null)
			{
				verticalTabPage.ToolTipText = verticalTabPage.VerticalTabPageAppearance.ToolTipText;
			}
			else
			{
				verticalTabPage.ToolTipText = verticalTabPage.Text;
			}
			graphics.Dispose();
		}
		catch
		{
		}
	}

	private void SetMinimumSize()
	{
		int num = base.TabPages.Count * _tabPageHeight + base.Margin.Top;
		MinimumSize = new Size(_minWidth, num);
	}

	private void UpdateFrameCoordinates()
	{
		int num = 0;
		foreach (TabPage tabPage in base.TabPages)
		{
			_ = tabPage;
			Rectangle tabRect = GetTabRect(num);
			if (tabRect.Y + tabRect.Height > _triangleStartY)
			{
				_triangleStartY = tabRect.Y + tabRect.Height;
			}
			if (tabRect.X + tabRect.Width > _triangleMaxX)
			{
				_triangleMaxX = tabRect.X + tabRect.Width;
			}
			num++;
		}
	}

	private void UpdateHotTrack()
	{
		int tabUnderCursor = GetTabUnderCursor();
		if (tabUnderCursor != _hotTrackTab)
		{
			if (_hotTrackTab != -1 && _hotTrackTab < base.TabCount)
			{
				Invalidate(GetTabRect(_hotTrackTab));
			}
			_hotTrackTab = tabUnderCursor;
			if (_hotTrackTab != -1 && _hotTrackTab < base.TabCount)
			{
				Invalidate(GetTabRect(_hotTrackTab));
			}
			Update();
		}
	}
}
