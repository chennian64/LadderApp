using System;
using System.ComponentModel;
using System.Drawing;
using System.Globalization;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

internal class FieldControl : TextBox
{
	private int _fieldId = -1;

	private bool _invalidKeyDown;

	private byte _rangeLower;

	private byte _rangeUpper = byte.MaxValue;

	public const byte MaximumValue = byte.MaxValue;

	public const byte MinimumValue = 0;

	public bool Blank => Text.Length == 0;

	public int FieldId
	{
		get
		{
			return _fieldId;
		}
		set
		{
			_fieldId = value;
		}
	}

	public override Size MinimumSize => System.Windows.Forms.TextRenderer.MeasureText("222", Font);

	public byte RangeLower
	{
		get
		{
			return _rangeLower;
		}
		set
		{
			if (value < 0)
			{
				_rangeLower = 0;
			}
			else if (value > _rangeUpper)
			{
				_rangeLower = _rangeUpper;
			}
			else
			{
				_rangeLower = value;
			}
			if (Value < _rangeLower)
			{
				Text = _rangeLower.ToString(CultureInfo.InvariantCulture);
			}
		}
	}

	public byte RangeUpper
	{
		get
		{
			return _rangeUpper;
		}
		set
		{
			if (value < _rangeLower)
			{
				_rangeUpper = _rangeLower;
			}
			else if (value > byte.MaxValue)
			{
				_rangeUpper = byte.MaxValue;
			}
			else
			{
				_rangeUpper = value;
			}
			if (Value > _rangeUpper)
			{
				Text = _rangeUpper.ToString(CultureInfo.InvariantCulture);
			}
		}
	}

	public byte Value
	{
		get
		{
			if (!byte.TryParse(Text, out var result))
			{
				return RangeLower;
			}
			return result;
		}
	}

	public event EventHandler<CedeFocusEventArgs> CedeFocusEvent;

	public event EventHandler<TextChangedEventArgs> TextChangedEvent;

	public FieldControl()
	{
		base.BorderStyle = BorderStyle.None;
		MaxLength = 3;
		base.Size = MinimumSize;
		base.TabStop = false;
		base.TextAlign = HorizontalAlignment.Center;
	}

	private static bool NumericKeyDown(KeyEventArgs e)
	{
		if ((e.KeyCode < Keys.NumPad0 || e.KeyCode > Keys.NumPad9) && (e.KeyCode < Keys.D0 || e.KeyCode > Keys.D9))
		{
			return false;
		}
		return true;
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		base.OnKeyDown(e);
		_invalidKeyDown = false;
		if (!NumericKeyDown(e) && !ValidKeyDown(e))
		{
			_invalidKeyDown = true;
		}
		if ((e.KeyCode == Keys.OemPeriod || e.KeyCode == Keys.Decimal || e.KeyCode == Keys.Space) && TextLength != 0 && SelectionLength == 0 && base.SelectionStart != 0 && this.CedeFocusEvent != null)
		{
			CedeFocusEventArgs e2 = new CedeFocusEventArgs
			{
				FieldId = FieldId,
				Direction = Direction.Forward,
				Selection = SelectionMode.All
			};
			this.CedeFocusEvent(this, e2);
		}
		if (e.KeyCode == Keys.Left || e.KeyCode == Keys.Up)
		{
			if (e.Modifiers == Keys.Control)
			{
				if (this.CedeFocusEvent != null)
				{
					CedeFocusEventArgs e3 = new CedeFocusEventArgs
					{
						FieldId = FieldId,
						Direction = Direction.Reverse,
						Selection = SelectionMode.All
					};
					this.CedeFocusEvent(this, e3);
				}
			}
			else if (SelectionLength == 0 && base.SelectionStart == 0 && this.CedeFocusEvent != null)
			{
				CedeFocusEventArgs e4 = new CedeFocusEventArgs
				{
					FieldId = FieldId,
					Direction = Direction.Reverse,
					Selection = SelectionMode.None
				};
				this.CedeFocusEvent(this, e4);
			}
		}
		if (e.KeyCode != Keys.Right && e.KeyCode != Keys.Down)
		{
			return;
		}
		if (e.Modifiers == Keys.Control)
		{
			if (this.CedeFocusEvent != null)
			{
				CedeFocusEventArgs e5 = new CedeFocusEventArgs
				{
					FieldId = FieldId,
					Direction = Direction.Forward,
					Selection = SelectionMode.All
				};
				this.CedeFocusEvent(this, e5);
			}
		}
		else if (SelectionLength == 0 && base.SelectionStart == Text.Length && this.CedeFocusEvent != null)
		{
			CedeFocusEventArgs e6 = new CedeFocusEventArgs
			{
				FieldId = FieldId,
				Direction = Direction.Forward,
				Selection = SelectionMode.None
			};
			this.CedeFocusEvent(this, e6);
		}
	}

	protected override void OnKeyPress(KeyPressEventArgs e)
	{
		if (_invalidKeyDown)
		{
			e.Handled = true;
		}
		base.OnKeyPress(e);
	}

	protected override void OnParentBackColorChanged(EventArgs e)
	{
		base.OnParentBackColorChanged(e);
		BackColor = base.Parent.BackColor;
	}

	protected override void OnParentForeColorChanged(EventArgs e)
	{
		base.OnParentForeColorChanged(e);
		ForeColor = base.Parent.ForeColor;
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		base.Size = MinimumSize;
	}

	protected override void OnTextChanged(EventArgs e)
	{
		base.OnTextChanged(e);
		if (!Blank)
		{
			if (!int.TryParse(Text, out var result))
			{
				Text = string.Empty;
			}
			else if (result > RangeUpper)
			{
				Text = RangeUpper.ToString(CultureInfo.InvariantCulture);
			}
			else
			{
				Text = result.ToString(CultureInfo.InvariantCulture);
			}
		}
		base.SelectionStart = TextLength;
		if (this.TextChangedEvent != null)
		{
			TextChangedEventArgs e2 = new TextChangedEventArgs
			{
				FieldId = FieldId,
				Text = Text
			};
			this.TextChangedEvent(this, e2);
		}
		if (Text.Length == MaxLength && Focused && this.CedeFocusEvent != null)
		{
			CedeFocusEventArgs e3 = new CedeFocusEventArgs
			{
				FieldId = FieldId,
				Direction = Direction.Forward,
				Selection = SelectionMode.All
			};
			this.CedeFocusEvent(this, e3);
		}
	}

	protected override void OnValidating(CancelEventArgs e)
	{
		base.OnValidating(e);
		if (!Blank && Value < RangeLower)
		{
			Text = RangeLower.ToString(CultureInfo.InvariantCulture);
		}
	}

	public void TakeFocus(Direction direction, SelectionMode selection)
	{
		Focus();
		if (selection == SelectionMode.All)
		{
			base.SelectionStart = 0;
			SelectionLength = TextLength;
		}
		else if (direction == Direction.Forward)
		{
			base.SelectionStart = 0;
		}
		else
		{
			base.SelectionStart = TextLength;
		}
	}

	public override string ToString()
	{
		return Value.ToString(CultureInfo.InvariantCulture);
	}

	private static bool ValidKeyDown(KeyEventArgs e)
	{
		if (e.KeyCode != Keys.Back && e.KeyCode != Keys.Delete && (e.Modifiers != Keys.Control || (e.KeyCode != Keys.C && e.KeyCode != Keys.V && e.KeyCode != Keys.X)))
		{
			return false;
		}
		return true;
	}
}
