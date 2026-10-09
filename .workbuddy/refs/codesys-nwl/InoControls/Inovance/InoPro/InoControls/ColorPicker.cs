using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class ColorPicker : UserControl
{
	private IColorItem[] _explicitColors;

	private bool _bAllowAdditionalColors = true;

	private bool _bAllowEmptyColor;

	private bool _bAllowUnknownColor;

	private static readonly StringFormat STRING_FORMAT;

	private static readonly IColorItem[] COLORS;

	private string _toolTip = string.Empty;

	private ToolTip _tt = new ToolTip();

	private WeakMulticastDelegate _ehSelectedColorChanged;

	private IContainer components;

	private ComboBox _comboBox;

	public Color[] Colors
	{
		set
		{
			_explicitColors = Array.ConvertAll(value, (Converter<Color, IColorItem>)((Color c) => new SimpleColorItem(c)));
			InitializeColors(_explicitColors);
		}
	}

	public object[][] NamedColors
	{
		set
		{
			_explicitColors = Array.ConvertAll(value, (Converter<object[], IColorItem>)((object[] c) => new NamedColorItem(c)));
			InitializeColors(_explicitColors);
		}
	}

	public string ToolTip
	{
		get
		{
			return _toolTip;
		}
		set
		{
			try
			{
				_toolTip = value;
				if (_tt != null)
				{
					_tt.SetToolTip(_comboBox, _toolTip);
				}
			}
			catch
			{
			}
		}
	}

	public Color Color
	{
		get
		{
			if (_comboBox.SelectedIndex >= 0)
			{
				return ((IColorItem)_comboBox.SelectedItem).Color;
			}
			return Color.Black;
		}
		set
		{
			foreach (IColorItem item in _comboBox.Items)
			{
				if (item is SimpleColorItem && item.Color.R == value.R && item.Color.G == value.G && item.Color.B == value.B)
				{
					_comboBox.SelectedItem = item;
					return;
				}
			}
			if (!_bAllowAdditionalColors)
			{
				return;
			}
			for (int num = _comboBox.Items.Count - 1; num >= 0; num--)
			{
				IColorItem colorItem2 = (IColorItem)_comboBox.Items[num];
				if (colorItem2 is SimpleColorItem && !colorItem2.Color.IsNamedColor)
				{
					_comboBox.Items.Remove(colorItem2);
					break;
				}
			}
			IColorItem colorItem3 = new SimpleColorItem(value);
			_comboBox.Items.Add(colorItem3);
			_comboBox.SelectedItem = colorItem3;
		}
	}

	public object[] SelectedNamedColor
	{
		get
		{
			if (_comboBox.SelectedItem is NamedColorItem namedColorItem)
			{
				return NamedColorHelper.CreateNamedColor(namedColorItem.Color, namedColorItem.CanonicalName, namedColorItem.Name);
			}
			if (_comboBox.SelectedItem is KnownColorItem)
			{
				KnownColorItem knownColorItem = (KnownColorItem)_comboBox.SelectedItem;
				return NamedColorHelper.CreateNamedColor(knownColorItem.Color, knownColorItem.Name, knownColorItem.Name);
			}
			return null;
		}
		set
		{
			if (value == null)
			{
				_comboBox.SelectedItem = null;
				return;
			}
			if (value.Length < 3)
			{
				throw new ArgumentException("SelectedNamedColor", "Unexpected size of describing array");
			}
			foreach (IColorItem item in _comboBox.Items)
			{
				if (item is NamedColorItem namedColorItem && namedColorItem.CanonicalName == NamedColorHelper.GetCanonicalName(value))
				{
					_comboBox.SelectedItem = item;
					return;
				}
			}
			NamedColorItem namedColorItem2 = new NamedColorItem(value);
			_comboBox.Items.Add(namedColorItem2);
			_comboBox.SelectedItem = namedColorItem2;
		}
	}

	public event EventHandler SelectedColorChanged
	{
		add
		{
			_ehSelectedColorChanged = WeakMulticastDelegate.CombineUnique(_ehSelectedColorChanged, value);
		}
		remove
		{
			_ehSelectedColorChanged = WeakMulticastDelegate.Remove(_ehSelectedColorChanged, value);
		}
	}

	public ColorPicker()
		: this(bAllowAdditionalColors: true)
	{
	}

	public ColorPicker(bool bAllowAdditionalColors)
		: this(bAllowAdditionalColors, bAllowEmptyColor: false)
	{
	}

	public ColorPicker(bool bAllowAdditionalColors, bool bAllowEmptyColor)
		: this(bAllowAdditionalColors, bAllowEmptyColor, bAllowUnknownColor: false)
	{
	}

	public ColorPicker(bool bAllowAdditionalColors, bool bAllowEmptyColor, bool bAllowUnknownColor)
	{
		_bAllowEmptyColor = bAllowEmptyColor;
		_bAllowUnknownColor = bAllowUnknownColor;
		InitializeComponent();
		InitializeColors(COLORS);
		_bAllowAdditionalColors = bAllowAdditionalColors;
	}

	public ColorPicker(Color[] colors)
		: this(colors, bAllowAdditionalColors: false)
	{
	}

	public ColorPicker(Color[] colors, bool bAllowAdditionalColors)
	{
		InitializeComponent();
		_explicitColors = Array.ConvertAll(colors, (Converter<Color, IColorItem>)((Color c) => new SimpleColorItem(c)));
		_bAllowAdditionalColors = bAllowAdditionalColors;
		InitializeColors(_explicitColors);
	}

	public ColorPicker(object[][] namedColors)
		: this(namedColors, bAllowAdditionalColors: true)
	{
	}

	public ColorPicker(object[][] namedColors, bool bAllowAdditionalColors)
	{
		if (namedColors == null)
		{
			throw new ArgumentNullException("namedColors");
		}
		InitializeComponent();
		_explicitColors = Array.ConvertAll(namedColors, (Converter<object[], IColorItem>)((object[] c) => new NamedColorItem(c)));
		_bAllowAdditionalColors = bAllowAdditionalColors;
		InitializeColors(_explicitColors);
	}

	private void InitializeColors(IColorItem[] colors)
	{
		_comboBox.BeginUpdate();
		_comboBox.Items.Clear();
		if (_bAllowEmptyColor)
		{
			NamedColorItem item = new NamedColorItem(new object[3]
			{
				Color.Empty,
				Strings.Color_Empty,
				Strings.Color_Empty
			});
			_comboBox.Items.Add(item);
		}
		if (_bAllowUnknownColor)
		{
			_comboBox.Items.Add(new UnknownColorItem());
		}
		foreach (IColorItem item2 in colors)
		{
			_comboBox.Items.Add(item2);
		}
		_comboBox.SelectedIndex = 0;
		_comboBox.EndUpdate();
	}

	static ColorPicker()
	{
		STRING_FORMAT = new StringFormat(StringFormat.GenericTypographic);
		STRING_FORMAT.Alignment = StringAlignment.Near;
		STRING_FORMAT.LineAlignment = StringAlignment.Center;
		STRING_FORMAT.FormatFlags |= StringFormatFlags.NoWrap;
		Array values = Enum.GetValues(typeof(KnownColor));
		Array.Sort(values, new ColorComparer());
		List<IColorItem> list = new List<IColorItem>();
		foreach (KnownColor item in values)
		{
			Color c = Color.FromKnownColor(item);
			if (!c.IsSystemColor && c.A > 0)
			{
				list.Add(new KnownColorItem(c));
			}
		}
		COLORS = list.ToArray();
	}

	public void SelectUnknownColor()
	{
		if (!_bAllowUnknownColor)
		{
			return;
		}
		foreach (IColorItem item in _comboBox.Items)
		{
			if (item is UnknownColorItem)
			{
				_comboBox.SelectedItem = item;
				break;
			}
		}
	}

	public bool IsUnknownColorSelected()
	{
		if (_bAllowUnknownColor)
		{
			return _comboBox.SelectedItem is UnknownColorItem;
		}
		return false;
	}

	private void OnDrawItem(object sender, DrawItemEventArgs e)
	{
		if (base.Enabled)
		{
			e.DrawBackground();
		}
		e.DrawFocusRectangle();
		if (e.Index >= 0)
		{
			IColorItem colorItem = (IColorItem)_comboBox.Items[e.Index];
			SolidBrush brush = new SolidBrush(e.ForeColor);
			SolidBrush brush2 = new SolidBrush(colorItem.Color);
			Rectangle rect = default(Rectangle);
			rect.X = 5;
			rect.Y = e.Bounds.Y + 3;
			rect.Width = e.Bounds.Height + 5;
			rect.Height = e.Bounds.Height - 7;
			Rectangle rectangle = default(Rectangle);
			rectangle.X = rect.Right + 3;
			rectangle.Y = e.Bounds.Y;
			rectangle.Width = e.Bounds.Width - rectangle.X;
			rectangle.Height = e.Bounds.Height;
			e.Graphics.FillRectangle(brush2, rect);
			e.Graphics.DrawRectangle(Pens.Black, rect);
			e.Graphics.DrawString(colorItem.Name, e.Font, brush, rectangle, STRING_FORMAT);
		}
	}

	private void OnSizeChanged(object sender, EventArgs e)
	{
		base.Width = _comboBox.Width;
		base.Height = _comboBox.Height;
	}

	private void OnSelectedIndexChanged(object sender, EventArgs e)
	{
		if (_ehSelectedColorChanged != null)
		{
			_ehSelectedColorChanged.Invoke(this, EventArgs.Empty);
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

	private void InitializeComponent()
	{
		this._comboBox = new System.Windows.Forms.ComboBox();
		base.SuspendLayout();
		this._comboBox.Dock = System.Windows.Forms.DockStyle.Fill;
		this._comboBox.DrawMode = System.Windows.Forms.DrawMode.OwnerDrawVariable;
		this._comboBox.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._comboBox.ItemHeight = 16;
		this._comboBox.Name = "_comboBox";
		this._comboBox.Size = new System.Drawing.Size(150, 22);
		this._comboBox.TabIndex = 0;
		this._comboBox.SizeChanged += new System.EventHandler(OnSizeChanged);
		this._comboBox.SelectedIndexChanged += new System.EventHandler(OnSelectedIndexChanged);
		this._comboBox.DrawItem += new System.Windows.Forms.DrawItemEventHandler(OnDrawItem);
		System.Windows.Forms.Control[] controls = new System.Windows.Forms.Control[1] { this._comboBox };
		base.Controls.AddRange(controls);
		base.Name = "ColorPicker";
		base.Size = new System.Drawing.Size(150, 22);
		base.ResumeLayout(false);
	}
}
