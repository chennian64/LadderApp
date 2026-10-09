using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Globalization;
using System.Text;
using System.Windows.Forms;
using Inovance.InoPro.InoControls;

namespace AM600.ControlContrib;

internal class FieldControl : TextBox
{
	private const int MeasureCharCount = 10;

	private int _fieldIndex = -1;

	private ValueFormat _valueFormat;

	private IValueFormatter _valueFormatter = new DecimalValue();

	private bool _leadingZeros;

	private bool _allowPrecedingZero;

	private int _rangeLow;

	private int _rangeHigh = int.MaxValue;

	private List<KeyEventArgs> _cedeFocusKeys = new List<KeyEventArgs>();

	public bool AllowPrecedingZero
	{
		get
		{
			return _allowPrecedingZero;
		}
		set
		{
			_allowPrecedingZero = value;
			if (!_allowPrecedingZero && !Blank)
			{
				Text = (_leadingZeros ? GetPaddedText() : GetCasedText());
			}
		}
	}

	public bool Blank => TextLength == 0;

	public int FieldIndex
	{
		get
		{
			return _fieldIndex;
		}
		set
		{
			_fieldIndex = value;
		}
	}

	public bool LeadingZeros
	{
		get
		{
			return _leadingZeros;
		}
		set
		{
			_leadingZeros = value;
			if (!Blank)
			{
				Text = (_leadingZeros ? GetPaddedText() : GetCasedText());
			}
		}
	}

	public override int MaxLength
	{
		get
		{
			return base.MaxLength;
		}
		set
		{
			if (value < 1)
			{
				value = 1;
			}
			else if (value > _valueFormatter.MaxFieldLength)
			{
				value = _valueFormatter.MaxFieldLength;
			}
			bool num = !Blank;
			int value2 = Value;
			base.MaxLength = value;
			ResetRange();
			ResetSize();
			if (num)
			{
				Value = value2;
			}
		}
	}

	public Point MidPoint
	{
		get
		{
			Point location = base.Location;
			location.Offset(base.Width / 2, base.Height / 2);
			return location;
		}
	}

	public new Size MinimumSize => CalculateMinimumSize();

	public string RegExString
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.Append(_valueFormatter.RegExString);
			stringBuilder.AppendFormat(CultureInfo.InvariantCulture, "{{0,{0}}}", new object[1] { MaxLength });
			return stringBuilder.ToString();
		}
	}

	public int RangeLow
	{
		get
		{
			return _rangeLow;
		}
		set
		{
			if (value < 0)
			{
				_rangeLow = 0;
			}
			else if (value > RangeHigh)
			{
				_rangeLow = RangeHigh;
			}
			else
			{
				_rangeLow = value;
			}
			if (!Blank && _valueFormatter.Value(Text) < _rangeLow)
			{
				Text = _valueFormatter.ValueText(_rangeLow, base.CharacterCasing);
			}
		}
	}

	public int RangeHigh
	{
		get
		{
			return _rangeHigh;
		}
		set
		{
			if (value < RangeLow)
			{
				_rangeHigh = RangeLow;
			}
			else if (value > _valueFormatter.MaxValue(MaxLength))
			{
				_rangeHigh = _valueFormatter.MaxValue(MaxLength);
			}
			else
			{
				_rangeHigh = value;
			}
			if (!Blank && _valueFormatter.Value(Text) > _rangeHigh)
			{
				Text = _valueFormatter.ValueText(_rangeHigh, base.CharacterCasing);
			}
		}
	}

	public override string Text
	{
		get
		{
			return base.Text;
		}
		set
		{
			base.Text = value;
			if (base.TextLength != 0 && LeadingZeros)
			{
				base.Text = GetPaddedText();
			}
		}
	}

	public int Value
	{
		get
		{
			int num = _valueFormatter.Value(Text);
			if (num < RangeLow)
			{
				return RangeLow;
			}
			return num;
		}
		set
		{
			Text = _valueFormatter.ValueText(value, base.CharacterCasing);
		}
	}

	public ValueFormat ValueFormat
	{
		get
		{
			return _valueFormat;
		}
		set
		{
			if (_valueFormat != value)
			{
				_valueFormat = value;
				bool flag = !Blank;
				int value2 = Value;
				switch (_valueFormat)
				{
				case ValueFormat.Decimal:
					_valueFormatter = new DecimalValue();
					break;
				case ValueFormat.Hexadecimal:
					_valueFormatter = new HexadecimalValue();
					break;
				}
				ResetRange();
				ResetCedeFocusKeys();
				ResetSize();
				if (flag)
				{
					Value = value2;
				}
			}
		}
	}

	public event EventHandler<CedeFocusEventArgs> CedeFocusEvent;

	public event EventHandler<FieldChangedEventArgs> FieldChangedEvent;

	public event EventHandler FieldSizeChangedEvent;

	public event EventHandler<FieldValidatedEventArgs> FieldValidatedEvent;

	public bool AddCedeFocusKey(KeyEventArgs e)
	{
		if (_valueFormatter.IsValidKey(e))
		{
			return false;
		}
		if (!_cedeFocusKeys.Contains(e))
		{
			_cedeFocusKeys.Add(e);
			return true;
		}
		return false;
	}

	public void ClearCedeFocusKeys()
	{
		_cedeFocusKeys.Clear();
	}

	public void ResetCedeFocusKeys()
	{
		ClearCedeFocusKeys();
		KeyEventArgs item = new KeyEventArgs(Keys.Space);
		_cedeFocusKeys.Add(item);
	}

	public void TakeFocus(Action action)
	{
		Focus();
		switch (action)
		{
		case Action.Trim:
			if (TextLength > 0)
			{
				int length = TextLength - 1;
				base.Text = Text.Substring(0, length);
			}
			base.SelectionStart = TextLength;
			break;
		case Action.Home:
			base.SelectionStart = 0;
			SelectionLength = 0;
			break;
		case Action.End:
			base.SelectionStart = TextLength;
			break;
		}
	}

	public void TakeFocus(Direction direction, Selection selection)
	{
		Focus();
		if (selection == Selection.All)
		{
			base.SelectionStart = 0;
			SelectionLength = TextLength;
		}
		else
		{
			base.SelectionStart = ((direction != 0) ? TextLength : 0);
		}
	}

	public override string ToString()
	{
		if (LeadingZeros)
		{
			return GetPaddedText();
		}
		if (!Blank)
		{
			return GetCasedText();
		}
		return _valueFormatter.ValueText(Value, base.CharacterCasing);
	}

	public FieldControl()
	{
		base.BorderStyle = BorderStyle.None;
		MaxLength = 3;
		base.Size = MinimumSize;
		base.TabStop = false;
		base.TextAlign = HorizontalAlignment.Center;
		ResetCedeFocusKeys();
	}

	protected override void OnFontChanged(EventArgs e)
	{
		base.OnFontChanged(e);
		base.Size = MinimumSize;
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		base.OnKeyDown(e);
		switch (e.KeyCode)
		{
		case Keys.Home:
			SendCedeFocusEvent(Action.Home);
			return;
		case Keys.End:
			SendCedeFocusEvent(Action.End);
			return;
		}
		if (IsCedeFocusKey(e))
		{
			SendCedeFocusEvent(Direction.Forward, Selection.All);
			e.SuppressKeyPress = true;
		}
		else if (IsForwardKey(e))
		{
			if (e.Control)
			{
				SendCedeFocusEvent(Direction.Forward, Selection.All);
			}
			else if (SelectionLength == 0 && base.SelectionStart == TextLength)
			{
				SendCedeFocusEvent(Direction.Forward, Selection.None);
			}
		}
		else if (IsReverseKey(e))
		{
			if (e.Control)
			{
				SendCedeFocusEvent(Direction.Reverse, Selection.All);
			}
			else if (SelectionLength == 0 && base.SelectionStart == 0)
			{
				SendCedeFocusEvent(Direction.Reverse, Selection.None);
			}
		}
		else if (IsBackspaceKey(e))
		{
			HandleBackspaceKey(e);
		}
		else if (!_valueFormatter.IsValidKey(e) && !IsEditKey(e) && !IsEnterKey(e))
		{
			e.SuppressKeyPress = true;
		}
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
		if (this.FieldSizeChangedEvent != null)
		{
			this.FieldSizeChangedEvent(this, EventArgs.Empty);
		}
	}

	protected override void OnTextChanged(EventArgs e)
	{
		base.OnTextChanged(e);
		if (!Blank)
		{
			int num = _valueFormatter.Value(Text);
			if (num > RangeHigh)
			{
				base.Text = _valueFormatter.ValueText(RangeHigh, base.CharacterCasing);
				base.SelectionStart = 0;
			}
			else if (TextLength == MaxLength && num < RangeLow)
			{
				base.Text = _valueFormatter.ValueText(RangeLow, base.CharacterCasing);
				base.SelectionStart = 0;
			}
			else
			{
				int textLength = TextLength;
				int num2 = base.SelectionStart;
				base.Text = GetCasedText();
				if (TextLength < textLength)
				{
					num2 -= textLength - TextLength;
					base.SelectionStart = Math.Max(0, num2);
				}
			}
		}
		SendFieldChangedEvent();
		if (TextLength == MaxLength && Focused && base.SelectionStart == TextLength)
		{
			SendCedeFocusEvent(Direction.Forward, Selection.All);
		}
	}

	protected override void OnValidating(CancelEventArgs e)
	{
		base.OnValidating(e);
		if (!Blank)
		{
			if (_valueFormatter.Value(Text) < RangeLow)
			{
				Text = _valueFormatter.ValueText(RangeLow, base.CharacterCasing);
			}
			if (LeadingZeros)
			{
				Text = GetPaddedText();
			}
		}
	}

	protected override void OnValidated(EventArgs e)
	{
		base.OnValidated(e);
		if (this.FieldValidatedEvent != null)
		{
			FieldValidatedEventArgs fieldValidatedEventArgs = new FieldValidatedEventArgs();
			fieldValidatedEventArgs.FieldIndex = FieldIndex;
			fieldValidatedEventArgs.Text = Text;
			this.FieldValidatedEvent(this, fieldValidatedEventArgs);
		}
	}

	protected override void WndProc(ref Message m)
	{
		if (m.Msg != 123)
		{
			base.WndProc(ref m);
		}
	}

	private Size CalculateMinimumSize()
	{
		Graphics graphics = Graphics.FromHwnd(base.Handle);
		Size characterSize = _valueFormatter.GetCharacterSize(graphics, Font, base.CharacterCasing);
		graphics.Dispose();
		characterSize.Width *= MaxLength;
		return characterSize;
	}

	private string GetCasedText()
	{
		int num = _valueFormatter.Value(Text);
		string text = _valueFormatter.ValueText(num, base.CharacterCasing);
		int num2 = 0;
		int num3 = 0;
		StringBuilder stringBuilder = new StringBuilder();
		bool flag = false;
		bool flag2 = false;
		while (num2 < TextLength && num3 < text.Length)
		{
			if (!flag && Text[num2] == '0')
			{
				if (LeadingZeros || AllowPrecedingZero)
				{
					stringBuilder.Append('0');
				}
				else if (!flag2 && num == 0)
				{
					stringBuilder.Append('0');
					flag2 = true;
				}
				num2++;
			}
			else if (Text[num2] == text[num3])
			{
				stringBuilder.Append(text[num3]);
				num2++;
				num3++;
				flag = true;
			}
			else if (char.IsUpper(Text[num2]))
			{
				stringBuilder.Append(char.ToUpper(text[num3], CultureInfo.InvariantCulture));
				num2++;
				num3++;
				flag = true;
			}
			else
			{
				num2++;
			}
		}
		return stringBuilder.ToString();
	}

	private string GetPaddedText()
	{
		StringBuilder stringBuilder = new StringBuilder(GetCasedText());
		while (stringBuilder.Length < MaxLength)
		{
			stringBuilder.Insert(0, '0');
		}
		return stringBuilder.ToString();
	}

	private void HandleBackspaceKey(KeyEventArgs e)
	{
		if (!base.ReadOnly && (TextLength == 0 || (base.SelectionStart == 0 && SelectionLength == 0)))
		{
			SendCedeFocusEvent(Action.Trim);
			e.SuppressKeyPress = true;
		}
	}

	private static bool IsBackspaceKey(KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Back)
		{
			return true;
		}
		return false;
	}

	private bool IsCedeFocusKey(KeyEventArgs e)
	{
		bool flag = false;
		foreach (KeyEventArgs cedeFocusKey in _cedeFocusKeys)
		{
			if (e.KeyCode == cedeFocusKey.KeyCode)
			{
				flag = true;
				break;
			}
		}
		if (flag && TextLength != 0 && SelectionLength == 0 && base.SelectionStart != 0)
		{
			return true;
		}
		return false;
	}

	private static bool IsEditKey(KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Back || e.KeyCode == Keys.Delete)
		{
			return true;
		}
		if (e.Modifiers == Keys.Control && (e.KeyCode == Keys.C || e.KeyCode == Keys.V || e.KeyCode == Keys.X))
		{
			return true;
		}
		return false;
	}

	private static bool IsEnterKey(KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Return || e.KeyCode == Keys.Return)
		{
			return true;
		}
		return false;
	}

	private static bool IsForwardKey(KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Right || e.KeyCode == Keys.Down)
		{
			return true;
		}
		return false;
	}

	private static bool IsReverseKey(KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Left || e.KeyCode == Keys.Up)
		{
			return true;
		}
		return false;
	}

	private void ResetRange()
	{
		RangeLow = 0;
		RangeHigh = _valueFormatter.MaxValue(base.MaxLength);
	}

	private void ResetSize()
	{
		base.Size = MinimumSize;
	}

	private void SendCedeFocusEvent(Action action)
	{
		if (this.CedeFocusEvent != null)
		{
			CedeFocusEventArgs cedeFocusEventArgs = new CedeFocusEventArgs();
			cedeFocusEventArgs.Action = action;
			cedeFocusEventArgs.FieldIndex = FieldIndex;
			this.CedeFocusEvent(this, cedeFocusEventArgs);
		}
	}

	private void SendCedeFocusEvent(Direction direction, Selection selection)
	{
		if (this.CedeFocusEvent != null)
		{
			CedeFocusEventArgs cedeFocusEventArgs = new CedeFocusEventArgs();
			cedeFocusEventArgs.Action = Action.None;
			cedeFocusEventArgs.Direction = direction;
			cedeFocusEventArgs.FieldIndex = FieldIndex;
			cedeFocusEventArgs.Selection = selection;
			this.CedeFocusEvent(this, cedeFocusEventArgs);
		}
	}

	private void SendFieldChangedEvent()
	{
		if (this.FieldChangedEvent != null)
		{
			FieldChangedEventArgs fieldChangedEventArgs = new FieldChangedEventArgs();
			fieldChangedEventArgs.FieldIndex = FieldIndex;
			fieldChangedEventArgs.Text = Text;
			this.FieldChangedEvent(this, fieldChangedEventArgs);
		}
	}
}
