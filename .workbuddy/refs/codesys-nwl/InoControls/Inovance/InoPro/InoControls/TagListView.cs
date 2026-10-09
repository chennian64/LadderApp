using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class TagListView : Panel
{
	private Brush _activeBrush = new SolidBrush(Color.FromArgb(100, Color.Lime));

	private Color _activeColor = Color.Lime;

	private Brush _backgroundBrush = new SolidBrush(Color.LightGray);

	private Color _backgroundColor = Color.LightGray;

	private Panel _dummy;

	private WeakMulticastDelegate _ehTagStateChanged;

	private float _fFactorHeight = 1f;

	private Font _font = new Font("Arial", 9f, FontStyle.Regular);

	private Brush _fontBrush = new SolidBrush(Color.WhiteSmoke);

	private Color _fontColor = Color.WhiteSmoke;

	private int _iCurrentSelectedTag = -1;

	private int _iNecessaryHeight = -1;

	private List<Rectangle> _positions = new List<Rectangle>();

	private ITagListViewItemProvider _provider;

	private Brush _selectionBrush = new SolidBrush(Color.FromArgb(100, Color.White));

	private TagListViewSelectionMode _selectionMode;

	private TagListViewItem[] _tags;

	[Browsable(true)]
	public Color ActiveColor
	{
		get
		{
			return _activeColor;
		}
		set
		{
			_activeColor = value;
			_activeBrush = new SolidBrush(Color.FromArgb(100, _activeColor));
		}
	}

	[Browsable(true)]
	public Color BackgroundColor
	{
		get
		{
			return _backgroundColor;
		}
		set
		{
			_backgroundColor = value;
			_backgroundBrush = new SolidBrush(_backgroundColor);
		}
	}

	public float FactorHeight => _fFactorHeight;

	[Browsable(true)]
	public override Font Font
	{
		get
		{
			return _font;
		}
		set
		{
			_font = value;
		}
	}

	public int NecessaryHeight => _iNecessaryHeight;

	public TagListViewItem SelectedItem
	{
		get
		{
			if (_tags != null && _iCurrentSelectedTag >= 0 && _iCurrentSelectedTag < _tags.Length)
			{
				return _tags[_iCurrentSelectedTag];
			}
			return null;
		}
	}

	public TagListViewSelectionMode SelectionMode
	{
		get
		{
			return _selectionMode;
		}
		set
		{
			_selectionMode = value;
		}
	}

	[Browsable(true)]
	public Color TagFontColor
	{
		get
		{
			return _fontColor;
		}
		set
		{
			_fontColor = value;
			_fontBrush = new SolidBrush(_fontColor);
		}
	}

	public event EventHandler TagStateChanged
	{
		add
		{
			_ehTagStateChanged = WeakMulticastDelegate.CombineUnique(_ehTagStateChanged, value);
		}
		remove
		{
			_ehTagStateChanged = WeakMulticastDelegate.Remove(_ehTagStateChanged, value);
		}
	}

	public TagListView()
	{
		InitializeComponent();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		AutoScroll = true;
		DoubleBuffered = true;
		_dummy.SetBounds(0, 0, 1, 1);
	}

	private void _panelTags_Click(object sender, EventArgs e)
	{
		Focus();
		if (!(e is MouseEventArgs mouseEventArgs))
		{
			return;
		}
		bool flag = false;
		int num = -1;
		TagListViewSelectionMode tagListViewSelectionMode = _selectionMode;
		if ((Control.ModifierKeys & Keys.Shift) == Keys.Shift)
		{
			tagListViewSelectionMode = ((tagListViewSelectionMode == TagListViewSelectionMode.SingleTagSelection) ? TagListViewSelectionMode.MultipleTagSelection : TagListViewSelectionMode.SingleTagSelection);
		}
		for (int i = 0; i < _positions.Count; i++)
		{
			if (_positions[i].Contains(mouseEventArgs.Location))
			{
				num = i;
				if (_tags[i].State == TagListViewItemState.Disabled)
				{
					_tags[i].State = TagListViewItemState.Enabled;
				}
				else
				{
					_tags[i].State = TagListViewItemState.Disabled;
				}
				if (flag || tagListViewSelectionMode == TagListViewSelectionMode.SingleTagSelection)
				{
					_tags[i].State = TagListViewItemState.Enabled;
				}
				OnTagStateChanged(new TagStateChangeEventArgs(_tags[i]));
			}
		}
		if (tagListViewSelectionMode == TagListViewSelectionMode.SingleTagSelection && num >= 0)
		{
			for (int j = 0; j < _positions.Count; j++)
			{
				if (j != num)
				{
					_tags[j].State = TagListViewItemState.Disabled;
					OnTagStateChanged(new TagStateChangeEventArgs(_tags[j]));
				}
			}
		}
		if (num >= 0)
		{
			Invalidate();
		}
	}

	private void _panelTags_MouseMove(object sender, MouseEventArgs e)
	{
		if (e == null)
		{
			return;
		}
		_iCurrentSelectedTag = -1;
		for (int i = 0; i < _positions.Count; i++)
		{
			if (_positions[i].Contains(e.Location))
			{
				_iCurrentSelectedTag = i;
			}
		}
		if (_iCurrentSelectedTag >= 0)
		{
			Invalidate();
		}
	}

	private void _panelTags_Paint(object sender, PaintEventArgs e)
	{
		Graphics graphics = e.Graphics;
		MessureTagRectangles(graphics);
		graphics.FillRectangle(_backgroundBrush, DisplayRectangle);
		for (int i = 0; i < _positions.Count; i++)
		{
			if (_positions[i].Width > 0 && _positions[i].Height > 0)
			{
				DrawButton(graphics, _positions[i], _tags[i], i == _iCurrentSelectedTag);
				graphics.DrawString(_tags[i].Text, _font, _fontBrush, _positions[i], GetStringFormat());
			}
		}
	}

	private void _panelTags_Resize(object sender, EventArgs e)
	{
		UpdateControls();
	}

	private void DrawButton(Graphics g, Rectangle rect, TagListViewItem item, bool bSelected)
	{
		g.SmoothingMode = SmoothingMode.HighQuality;
		LinearGradientBrush linearGradientBrush = new LinearGradientBrush(rect, Color.FromArgb(-6710887), Color.FromArgb(-11711155), LinearGradientMode.Vertical);
		ColorBlend colorBlend = new ColorBlend();
		colorBlend.Positions = new float[6] { 0f, 0.26685f, 0.4811f, 0.6772f, 0.8612f, 1f };
		ColorBlend colorBlend2 = colorBlend;
		colorBlend2.Colors = new Color[6]
		{
			Color.FromArgb(-6710887),
			Color.FromArgb(-6908266),
			Color.FromArgb(-7566196),
			Color.FromArgb(-8684677),
			Color.FromArgb(-10263709),
			Color.FromArgb(-11711155)
		};
		linearGradientBrush.InterpolationColors = colorBlend2;
		DrawRoundRect(g, rect, linearGradientBrush, new Pen(Color.FromArgb(-9211021), 1f));
		if (item.State == TagListViewItemState.Enabled)
		{
			DrawRoundRect(g, rect, _activeBrush, new Pen(Color.FromArgb(-9211021), 1f));
		}
		if (bSelected)
		{
			DrawRoundRect(g, rect, _selectionBrush, new Pen(Color.FromArgb(-9211021), 1f));
		}
	}

	private void DrawRoundRect(Graphics g, Rectangle rect, Brush brush, Pen pen)
	{
		GraphicsPath graphicsPath = new GraphicsPath();
		Math.Min(rect.Width, rect.Height);
		int num = 10;
		Size size = new Size(num, num);
		graphicsPath.AddLine(rect.Left + size.Width / 2, rect.Top, rect.Right - size.Width / 2, rect.Top);
		graphicsPath.AddArc(rect.Right - size.Width, rect.Top, size.Width, size.Height, 270f, 90f);
		graphicsPath.AddLine(rect.Right, rect.Top + size.Height / 2, rect.Right, rect.Bottom - size.Height / 2);
		graphicsPath.AddArc(rect.Right - size.Width, rect.Bottom - size.Height, size.Width, size.Height, 0f, 90f);
		graphicsPath.AddLine(rect.Right - size.Width / 2, rect.Bottom, rect.Left + size.Width / 2, rect.Bottom);
		graphicsPath.AddArc(rect.Left, rect.Bottom - size.Height, size.Width, size.Height, 90f, 90f);
		graphicsPath.AddLine(rect.Left, rect.Bottom - size.Height / 2, rect.Left, rect.Top + size.Height / 2);
		graphicsPath.AddArc(rect.Left, rect.Top, size.Width, size.Height, 180f, 90f);
		g.FillPath(brush, graphicsPath);
		g.DrawPath(pen, graphicsPath);
	}

	public static StringFormat GetStringFormat()
	{
		StringFormat stringFormat = null;
		stringFormat = new StringFormat(StringFormatFlags.NoWrap)
		{
			Trimming = StringTrimming.EllipsisCharacter,
			Alignment = StringAlignment.Center,
			LineAlignment = StringAlignment.Center
		};
		float[] tabStops = new float[2] { 50f, 50f };
		stringFormat.SetTabStops(0f, tabStops);
		return stringFormat;
	}

	private void InitializeComponent()
	{
		this._dummy = new System.Windows.Forms.Panel();
		base.SuspendLayout();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(Inovance.InoPro.InoControls.TagListView));
		componentResourceManager.ApplyResources(this._dummy, "_dummy");
		this._dummy.Name = "_dummy";
		this.Anchor = System.Windows.Forms.AnchorStyles.Top | System.Windows.Forms.AnchorStyles.Bottom | System.Windows.Forms.AnchorStyles.Left | System.Windows.Forms.AnchorStyles.Right;
		this.Font = new System.Drawing.Font("Microsoft Sans Serif", 12f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.Location = new System.Drawing.Point(3, 3);
		base.Name = "_panelTags";
		base.Size = new System.Drawing.Size(336, 307);
		base.TabIndex = 0;
		base.Click += new System.EventHandler(_panelTags_Click);
		base.Paint += new System.Windows.Forms.PaintEventHandler(_panelTags_Paint);
		base.MouseMove += new System.Windows.Forms.MouseEventHandler(_panelTags_MouseMove);
		base.Resize += new System.EventHandler(_panelTags_Resize);
		base.Controls.Add(this._dummy);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "TagListView";
		base.ResumeLayout(false);
	}

	private void MessureTagRectangles(Graphics g)
	{
		if (g == null || _tags == null)
		{
			return;
		}
		int num = 0;
		int num2 = 0;
		int num3 = (int)((double)_font.SizeInPoints * 2.5);
		int num4 = base.Width;
		if (base.VScroll)
		{
			num4 -= SystemInformation.VerticalScrollBarWidth;
		}
		int num5 = num4;
		_positions.Clear();
		int iStartIndex = 0;
		TagListViewItem[] tags = _tags;
		foreach (TagListViewItem tagListViewItem in tags)
		{
			SizeF sizeF = g.MeasureString(tagListViewItem.Text, _font);
			sizeF.Width += 10f;
			if (sizeF.Width > (float)(num5 - num2))
			{
				SetRemainingSpace(iStartIndex, _positions.Count, num5 - num2);
				num++;
				num2 = 0;
				iStartIndex = _positions.Count;
			}
			_positions.Add(new Rectangle(num2, num * num3 + base.AutoScrollPosition.Y, (int)sizeF.Width, num3 - 2));
			num2 += (int)sizeF.Width + 2;
		}
		SetRemainingSpace(iStartIndex, _positions.Count, num5 - num2);
		_iNecessaryHeight = (num + 1) * num3;
		_dummy.SetBounds(0, _iNecessaryHeight, 1, 1);
		_iNecessaryHeight += num3 + 5;
		_iNecessaryHeight = (int)((float)_iNecessaryHeight * _fFactorHeight);
		if (_tags.Length == 0)
		{
			_iNecessaryHeight = 0;
		}
	}

	protected virtual void OnTagStateChanged(TagStateChangeEventArgs e)
	{
		if (_ehTagStateChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehTagStateChanged.Invoke(args);
		}
	}

	protected override void ScaleControl(SizeF factor, BoundsSpecified specified)
	{
		if ((specified & BoundsSpecified.Height) != 0 && _fFactorHeight != factor.Height)
		{
			_fFactorHeight = factor.Height;
		}
		base.ScaleControl(factor, specified);
	}

	private void SetProviderItems()
	{
		if (_provider != null)
		{
			_tags = _provider.GetTagListViewItems();
			UpdateControls();
		}
	}

	private void SetRemainingSpace(int iStartIndex, int iEndIndex, int iRemainingSpace)
	{
		if (iEndIndex < iStartIndex)
		{
			return;
		}
		if (iEndIndex == iStartIndex)
		{
			iEndIndex++;
		}
		int num = base.Width;
		if (base.VScroll)
		{
			num -= SystemInformation.VerticalScrollBarWidth;
		}
		int num2 = iRemainingSpace / (iEndIndex - iStartIndex);
		int num3 = 0;
		for (int i = iStartIndex; i < iEndIndex; i++)
		{
			if (i < _positions.Count)
			{
				Rectangle value = _positions[i];
				if (i == iEndIndex - 1)
				{
					value.Width = num - num3 - 1;
				}
				else
				{
					value.Width += num2;
				}
				value.X = num3;
				_positions[i] = value;
				num3 = value.X + value.Width + 2;
			}
		}
	}

	public void SetTagListViewItemProvider(ITagListViewItemProvider provider)
	{
		_provider = provider;
		SetProviderItems();
	}

	public void UpdateControls()
	{
		Invalidate();
		Update();
	}
}
