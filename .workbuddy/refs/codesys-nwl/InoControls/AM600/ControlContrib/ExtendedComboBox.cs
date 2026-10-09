using System;
using System.ComponentModel;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace AM600.ControlContrib;

[ComVisible(false)]
public class ExtendedComboBox : ComboBox
{
	private NonScalableTextBox _textbox;

	private bool _isReadOnly;

	private bool _visible = true;

	[Browsable(true)]
	[DefaultValue(false)]
	[Category("Behavior")]
	[Description("Controls whether the value in the combobox control can be changed or not")]
	public bool ReadOnly
	{
		get
		{
			return _isReadOnly;
		}
		set
		{
			if (value != _isReadOnly)
			{
				_isReadOnly = value;
				ShowControl();
			}
		}
	}

	public new bool Visible
	{
		get
		{
			return _visible;
		}
		set
		{
			_visible = value;
			ShowControl();
			if (!_textbox.Visible)
			{
				_textbox.TabStop = false;
				base.TabStop = true;
			}
			else
			{
				_textbox.TabStop = true;
				base.TabStop = false;
			}
		}
	}

	public ExtendedComboBox()
	{
		_textbox = new NonScalableTextBox();
	}

	public new void Hide()
	{
		Visible = false;
	}

	public new void Show()
	{
		Visible = true;
	}

	private void AddTextbox()
	{
		_textbox.ReadOnly = true;
		_textbox.Location = base.Location;
		_textbox.Size = base.Size;
		_textbox.Dock = Dock;
		_textbox.Anchor = Anchor;
		_textbox.Enabled = base.Enabled;
		_textbox.Visible = Visible;
		_textbox.RightToLeft = RightToLeft;
		_textbox.Font = Font;
		_textbox.Text = Text;
		_textbox.TabStop = base.TabStop;
		_textbox.TabIndex = base.TabIndex;
		ShowControl();
	}

	private void ShowControl()
	{
		if (_isReadOnly)
		{
			_textbox.Visible = _visible && base.Enabled;
			base.Visible = _visible && !base.Enabled;
			_textbox.Text = Text;
		}
		else
		{
			_textbox.Visible = false;
			base.Visible = _visible;
		}
	}

	protected override void OnParentChanged(EventArgs e)
	{
		base.OnParentChanged(e);
		if (base.Parent != null)
		{
			AddTextbox();
		}
		_textbox.Parent = base.Parent;
	}

	protected override void OnSelectedIndexChanged(EventArgs e)
	{
		base.OnSelectedIndexChanged(e);
		if (base.SelectedItem == null)
		{
			_textbox.Clear();
		}
		else
		{
			_textbox.Text = base.SelectedItem.ToString();
		}
	}

	protected override void OnDropDownStyleChanged(EventArgs e)
	{
		base.OnDropDownStyleChanged(e);
		_textbox.Text = Text;
	}

	protected override void OnFontChanged(EventArgs e)
	{
		base.OnFontChanged(e);
		_textbox.Font = Font;
	}

	protected override void OnResize(EventArgs e)
	{
		base.OnResize(e);
		_textbox.Size = base.Size;
	}

	protected override void OnDockChanged(EventArgs e)
	{
		base.OnDockChanged(e);
		_textbox.Dock = Dock;
	}

	protected override void OnEnabledChanged(EventArgs e)
	{
		base.OnEnabledChanged(e);
		ShowControl();
	}

	protected override void OnRightToLeftChanged(EventArgs e)
	{
		base.OnRightToLeftChanged(e);
		_textbox.RightToLeft = RightToLeft;
	}

	protected override void OnTextChanged(EventArgs e)
	{
		base.OnTextChanged(e);
		_textbox.Text = Text;
	}

	protected override void OnLocationChanged(EventArgs e)
	{
		base.OnLocationChanged(e);
		_textbox.Location = base.Location;
	}

	protected override void OnTabIndexChanged(EventArgs e)
	{
		base.OnTabIndexChanged(e);
		_textbox.TabIndex = base.TabIndex;
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		this.Font = new System.Drawing.Font("Tahoma", 8.25f, System.Drawing.FontStyle.Regular, System.Drawing.GraphicsUnit.Point, 0);
		base.ResumeLayout(false);
	}
}
