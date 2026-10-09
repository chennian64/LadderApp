using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Globalization;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Inovance.InoPro.InoControls;

namespace AM600.ControlContrib;

[Designer(typeof(FlexFieldControlDesigner))]
public class FlexFieldControl : Control
{
	private bool _autoHeight = true;

	private bool _backColorChanged;

	private BorderStyle _borderStyle = BorderStyle.Fixed3D;

	private List<FieldControl> _fieldControls = new List<FieldControl>();

	private int _fieldCount = 3;

	private bool _focused;

	private bool _hasMouse;

	private bool _readOnly;

	private TextBox _referenceTextBox = new TextBox();

	private List<SeparatorControl> _separatorControls = new List<SeparatorControl>();

	private Size Fixed3DOffset = new Size(3, 3);

	private Size FixedSingleOffset = new Size(2, 2);

	[Browsable(true)]
	public bool AllowInternalTab
	{
		get
		{
			using (List<FieldControl>.Enumerator enumerator = _fieldControls.GetEnumerator())
			{
				if (enumerator.MoveNext())
				{
					return enumerator.Current.TabStop;
				}
			}
			return false;
		}
		set
		{
			foreach (FieldControl fieldControl in _fieldControls)
			{
				fieldControl.TabStop = value;
			}
		}
	}

	public bool AnyBlank
	{
		get
		{
			foreach (FieldControl fieldControl in _fieldControls)
			{
				if (fieldControl.Blank)
				{
					return true;
				}
			}
			return false;
		}
	}

	[Browsable(true)]
	public bool AutoHeight
	{
		get
		{
			return _autoHeight;
		}
		set
		{
			if (_autoHeight != value)
			{
				_autoHeight = value;
				if (_autoHeight)
				{
					AdjustSize();
				}
			}
		}
	}

	public int Baseline
	{
		get
		{
			int num = GetTextMetrics(base.Handle, Font).tmAscent + 1;
			switch (BorderStyle)
			{
			case BorderStyle.Fixed3D:
				num += Fixed3DOffset.Height;
				break;
			case BorderStyle.FixedSingle:
				num += FixedSingleOffset.Height;
				break;
			}
			return num;
		}
	}

	public bool Blank
	{
		get
		{
			foreach (FieldControl fieldControl in _fieldControls)
			{
				if (!fieldControl.Blank)
				{
					return false;
				}
			}
			return true;
		}
	}

	[Browsable(true)]
	public BorderStyle BorderStyle
	{
		get
		{
			return _borderStyle;
		}
		set
		{
			if (_borderStyle != value)
			{
				_borderStyle = value;
				AdjustSize();
				Invalidate();
			}
		}
	}

	[Browsable(true)]
	public int FieldCount
	{
		get
		{
			return _fieldCount;
		}
		set
		{
			if (value < 1)
			{
				value = 1;
			}
			if (value != _fieldCount)
			{
				_fieldCount = value;
				InitializeControls();
				AdjustSize();
			}
		}
	}

	public override bool Focused
	{
		get
		{
			foreach (FieldControl fieldControl in _fieldControls)
			{
				if (fieldControl.Focused)
				{
					return true;
				}
			}
			return false;
		}
	}

	[Browsable(true)]
	public new Size MinimumSize => CalculateMinimumSize();

	[Browsable(true)]
	public bool ReadOnly
	{
		get
		{
			return _readOnly;
		}
		set
		{
			_readOnly = value;
			foreach (FieldControl fieldControl in _fieldControls)
			{
				fieldControl.ReadOnly = _readOnly;
			}
			foreach (SeparatorControl separatorControl in _separatorControls)
			{
				separatorControl.ReadOnly = _readOnly;
			}
			Invalidate();
		}
	}

	[Bindable(true)]
	[Browsable(true)]
	[DesignerSerializationVisibility(DesignerSerializationVisibility.Visible)]
	public override string Text
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			for (int i = 0; i < FieldCount; i++)
			{
				stringBuilder.Append(_separatorControls[i].Text);
				stringBuilder.Append(_fieldControls[i].Text);
			}
			stringBuilder.Append(_separatorControls[FieldCount].Text);
			return stringBuilder.ToString();
		}
		set
		{
			Parse(value);
		}
	}

	protected override Size DefaultSize => CalculateMinimumSize();

	private bool HasMouse => DisplayRectangle.Contains(PointToClient(Control.MousePosition));

	public event EventHandler<FieldChangedEventArgs> FieldChangedEvent;

	public event EventHandler<FieldValidatedEventArgs> FieldValidatedEvent;

	public void AddCedeFocusKey(KeyEventArgs e)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.AddCedeFocusKey(e);
		}
	}

	public bool AddCedeFocusKey(int fieldIndex, KeyEventArgs e)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].AddCedeFocusKey(e);
		}
		return false;
	}

	public void Clear()
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.Clear();
		}
	}

	public void ClearCedeFocusKeys()
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.ClearCedeFocusKeys();
		}
	}

	public void ClearCedeFocusKeys(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].ClearCedeFocusKeys();
		}
	}

	public bool GetAllowPrecedingZero(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].AllowPrecedingZero;
		}
		return false;
	}

	public CharacterCasing GetCasing(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].CharacterCasing;
		}
		return CharacterCasing.Normal;
	}

	public string GetFieldText(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].Text;
		}
		return string.Empty;
	}

	public bool GetLeadingZeros(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].LeadingZeros;
		}
		return false;
	}

	public int GetMaxLength(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].MaxLength;
		}
		return 0;
	}

	public int GetRangeHigh(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].RangeHigh;
		}
		return 0;
	}

	public int GetRangeLow(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].RangeLow;
		}
		return 0;
	}

	public string GetSeparatorText(int separatorIndex)
	{
		if (IsValidSeparatorIndex(separatorIndex))
		{
			return _separatorControls[separatorIndex].Text;
		}
		return string.Empty;
	}

	public int GetValue(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].Value;
		}
		return 0;
	}

	public ValueFormat GetValueFormat(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].ValueFormat;
		}
		return ValueFormat.Decimal;
	}

	public bool HasFocus(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].Focused;
		}
		return false;
	}

	public bool IsBlank(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			return _fieldControls[fieldIndex].Blank;
		}
		return false;
	}

	public void ResetCedeFocusKeys()
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.ResetCedeFocusKeys();
		}
	}

	public void ResetCedeFocusKeys(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].ResetCedeFocusKeys();
		}
	}

	public void SetAllowPrecedingZero(bool allowPrecedingZero)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.AllowPrecedingZero = allowPrecedingZero;
		}
	}

	public void SetAllowPrecedingZero(int fieldIndex, bool allowPrecedingZero)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].AllowPrecedingZero = allowPrecedingZero;
		}
	}

	public void SetCasing(CharacterCasing casing)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.CharacterCasing = casing;
			fieldControl.Size = fieldControl.MinimumSize;
		}
	}

	public void SetCasing(int fieldIndex, CharacterCasing casing)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].CharacterCasing = casing;
			_fieldControls[fieldIndex].Size = _fieldControls[fieldIndex].MinimumSize;
		}
	}

	public void SetFieldText(string text)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.Text = text;
		}
	}

	public void SetFieldText(int fieldIndex, string text)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].Text = text;
		}
	}

	public void SetFocus(int fieldIndex)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].TakeFocus(Direction.Forward, Selection.All);
		}
	}

	public void SetLeadingZeros(bool leadingZeros)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.LeadingZeros = leadingZeros;
		}
	}

	public void SetLeadingZeros(int fieldIndex, bool leadingZeros)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].LeadingZeros = leadingZeros;
		}
	}

	public void SetMaxLength(int maxLength)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.MaxLength = maxLength;
		}
		AdjustSize();
	}

	public void SetMaxLength(int fieldIndex, int maxLength)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].MaxLength = maxLength;
		}
		AdjustSize();
	}

	public void SetRange(int low, int high)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.RangeLow = low;
			fieldControl.RangeHigh = high;
		}
	}

	public void SetRange(int fieldIndex, int low, int high)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].RangeLow = low;
			_fieldControls[fieldIndex].RangeHigh = high;
		}
	}

	public void SetSeparatorText(string text)
	{
		foreach (SeparatorControl separatorControl in _separatorControls)
		{
			separatorControl.Text = text;
		}
		AdjustSize();
	}

	public void SetSeparatorText(int separatorIndex, string text)
	{
		if (IsValidSeparatorIndex(separatorIndex))
		{
			_separatorControls[separatorIndex].Text = text;
			AdjustSize();
		}
	}

	public void SetValue(int value)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.Value = value;
		}
	}

	public void SetValue(int fieldIndex, int value)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].Value = value;
		}
	}

	public void SetValueFormat(ValueFormat format)
	{
		foreach (FieldControl fieldControl in _fieldControls)
		{
			fieldControl.ValueFormat = format;
		}
		AdjustSize();
	}

	public void SetValueFormat(int fieldIndex, ValueFormat format)
	{
		if (IsValidFieldIndex(fieldIndex))
		{
			_fieldControls[fieldIndex].ValueFormat = format;
		}
		AdjustSize();
	}

	public override string ToString()
	{
		StringBuilder stringBuilder = new StringBuilder();
		for (int i = 0; i < FieldCount; i++)
		{
			stringBuilder.Append(_separatorControls[i].ToString());
			stringBuilder.Append(_fieldControls[i].ToString());
		}
		stringBuilder.Append(_separatorControls[FieldCount].ToString());
		return stringBuilder.ToString();
	}

	protected FlexFieldControl()
	{
		Cursor = Cursors.IBeam;
		InitializeControls();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.ContainerControl, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		SetStyle(ControlStyles.ResizeRedraw, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		AdjustSize();
	}

	protected override void OnBackColorChanged(EventArgs e)
	{
		base.OnBackColorChanged(e);
		_backColorChanged = true;
	}

	protected override void OnFontChanged(EventArgs e)
	{
		Point location = base.Location;
		base.OnFontChanged(e);
		base.Location = location;
		AdjustSize();
	}

	protected override void OnGotFocus(EventArgs e)
	{
		base.OnGotFocus(e);
		_focused = true;
		_fieldControls[0].TakeFocus(Direction.Forward, Selection.All);
	}

	protected override void OnLostFocus(EventArgs e)
	{
		if (!Focused)
		{
			base.OnLostFocus(e);
			_focused = false;
		}
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		base.OnMouseDown(e);
		HandleMouseDown(e.Location);
	}

	protected override void OnMouseEnter(EventArgs e)
	{
		if (!_hasMouse)
		{
			_hasMouse = true;
			base.OnMouseEnter(e);
		}
	}

	protected override void OnMouseLeave(EventArgs e)
	{
		if (!HasMouse)
		{
			base.OnMouseLeave(e);
			_hasMouse = false;
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		Color color = BackColor;
		if (!_backColorChanged && (!base.Enabled || ReadOnly))
		{
			color = SystemColors.Control;
		}
		using (SolidBrush brush = new SolidBrush(color))
		{
			e.Graphics.FillRectangle(brush, base.ClientRectangle);
		}
		Rectangle bounds = new Rectangle(base.ClientRectangle.Left, base.ClientRectangle.Top, base.ClientRectangle.Width - 1, base.ClientRectangle.Height - 1);
		switch (BorderStyle)
		{
		case BorderStyle.Fixed3D:
			if (Application.RenderWithVisualStyles)
			{
				ControlPaint.DrawVisualStyleBorder(e.Graphics, bounds);
			}
			else
			{
				ControlPaint.DrawBorder3D(e.Graphics, base.ClientRectangle, Border3DStyle.Sunken);
			}
			break;
		case BorderStyle.FixedSingle:
			ControlPaint.DrawBorder(e.Graphics, base.ClientRectangle, SystemColors.WindowFrame, ButtonBorderStyle.Solid);
			break;
		}
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		AdjustSize();
	}

	private static NativeMethods.TEXTMETRIC GetTextMetrics(IntPtr hwnd, Font font)
	{
		IntPtr windowDC = NativeMethods.GetWindowDC(hwnd);
		IntPtr intPtr = font.ToHfont();
		try
		{
			IntPtr hgdiobj = NativeMethods.SelectObject(windowDC, intPtr);
			NativeMethods.GetTextMetrics(windowDC, out var lptm);
			NativeMethods.SelectObject(windowDC, hgdiobj);
			return lptm;
		}
		finally
		{
			NativeMethods.ReleaseDC(hwnd, windowDC);
			NativeMethods.DeleteObject(intPtr);
		}
	}

	private void AdjustSize()
	{
		Size minimumSize = MinimumSize;
		int num = minimumSize.Width;
		int num2 = minimumSize.Height;
		if (base.Width > num)
		{
			num = base.Width;
		}
		if (base.Height > num2 && !AutoHeight)
		{
			num2 = base.Height;
		}
		base.Size = new Size(num, num2);
		LayoutControls();
	}

	private Size CalculateMinimumSize()
	{
		Size result = default(Size);
		foreach (FieldControl fieldControl in _fieldControls)
		{
			result.Width += fieldControl.Width;
			result.Height = Math.Max(result.Height, fieldControl.Height);
		}
		foreach (SeparatorControl separatorControl in _separatorControls)
		{
			result.Width += separatorControl.Width;
			result.Height = Math.Max(result.Height, separatorControl.Height);
		}
		switch (BorderStyle)
		{
		case BorderStyle.Fixed3D:
			result.Width += 2 * Fixed3DOffset.Width;
			result.Height = GetSuggestedHeight();
			break;
		case BorderStyle.FixedSingle:
			result.Width += 2 * FixedSingleOffset.Width;
			result.Height = GetSuggestedHeight();
			break;
		}
		return result;
	}

	private void Cleanup()
	{
		foreach (SeparatorControl separatorControl in _separatorControls)
		{
			base.Controls.Remove(separatorControl);
			separatorControl.Dispose();
		}
		foreach (FieldControl fieldControl in _fieldControls)
		{
			base.Controls.Remove(fieldControl);
			fieldControl.Dispose();
		}
		_separatorControls.Clear();
		_fieldControls.Clear();
	}

	private int GetSuggestedHeight()
	{
		_referenceTextBox.AutoSize = true;
		_referenceTextBox.BorderStyle = BorderStyle;
		_referenceTextBox.Font = Font;
		return _referenceTextBox.Height;
	}

	private void HandleMouseDown(Point location)
	{
		int num = FieldCount * 2 - 1;
		Point[] array = new Point[num];
		for (int i = 0; i < FieldCount; i++)
		{
			array[i * 2] = _fieldControls[i].MidPoint;
			if (i < FieldCount - 1)
			{
				array[i * 2 + 1] = _separatorControls[i + 1].MidPoint;
			}
		}
		int j = 0;
		int num2 = 0;
		Direction direction = Direction.Forward;
		for (; j < num && location.X >= array[j].X; j++)
		{
			if (direction == Direction.Forward)
			{
				direction = Direction.Reverse;
				continue;
			}
			direction = Direction.Forward;
			num2++;
		}
		if (j == num)
		{
			direction = Direction.Reverse;
		}
		_fieldControls[num2].TakeFocus(direction, Selection.None);
	}

	private void InitializeControls()
	{
		Cleanup();
		base.BackColor = SystemColors.Window;
		_backColorChanged = false;
		for (int i = 0; i < FieldCount; i++)
		{
			FieldControl fieldControl = new FieldControl();
			fieldControl.CreateControl();
			fieldControl.FieldIndex = i;
			fieldControl.Name = "FlexFieldCtrl" + i.ToString(CultureInfo.InvariantCulture);
			fieldControl.Parent = this;
			fieldControl.ReadOnly = ReadOnly;
			fieldControl.CedeFocusEvent += OnFocusCeded;
			fieldControl.FieldChangedEvent += OnFieldChanged;
			fieldControl.GotFocus += OnFieldGotFocus;
			fieldControl.KeyDown += OnFieldKeyDown;
			fieldControl.KeyPress += OnFieldKeyPressed;
			fieldControl.KeyUp += OnFieldKeyUp;
			fieldControl.LostFocus += OnFieldLostFocus;
			fieldControl.PreviewKeyDown += OnFieldPreviewKeyDown;
			fieldControl.FieldSizeChangedEvent += OnFieldSizeChanged;
			fieldControl.FieldValidatedEvent += OnFieldValidated;
			fieldControl.Click += OnSubControlClicked;
			fieldControl.DoubleClick += OnSubControlDoubleClicked;
			fieldControl.MouseClick += OnSubControlMouseClicked;
			fieldControl.MouseDoubleClick += OnSubControlMouseDoubleClicked;
			fieldControl.MouseEnter += OnSubControlMouseEntered;
			fieldControl.MouseHover += OnSubControlMouseHovered;
			fieldControl.MouseLeave += OnSubControlMouseLeft;
			fieldControl.MouseMove += OnSubControlMouseMoved;
			_fieldControls.Add(fieldControl);
			base.Controls.Add(fieldControl);
		}
		for (int j = 0; j < FieldCount + 1; j++)
		{
			SeparatorControl separatorControl = new SeparatorControl();
			separatorControl.CreateControl();
			separatorControl.Name = "SeperatorCtrl" + j.ToString(CultureInfo.InvariantCulture);
			separatorControl.Parent = this;
			separatorControl.ReadOnly = ReadOnly;
			separatorControl.SeparatorIndex = j;
			separatorControl.SeparatorMouseEvent += OnSeparatorMouseEvent;
			separatorControl.SeparatorSizeChangedEvent += OnSeparatorSizeChanged;
			separatorControl.Click += OnSubControlClicked;
			separatorControl.DoubleClick += OnSubControlDoubleClicked;
			separatorControl.MouseClick += OnSubControlMouseClicked;
			separatorControl.MouseDoubleClick += OnSubControlMouseDoubleClicked;
			separatorControl.MouseEnter += OnSubControlMouseEntered;
			separatorControl.MouseHover += OnSubControlMouseHovered;
			separatorControl.MouseLeave += OnSubControlMouseLeft;
			separatorControl.MouseMove += OnSubControlMouseMoved;
			_separatorControls.Add(separatorControl);
			base.Controls.Add(separatorControl);
		}
		for (int k = 0; k < _separatorControls.Count; k++)
		{
			string text = ((k != 0) ? ((k != _separatorControls.Count - 1) ? "><" : ">") : "<");
			_separatorControls[k].Text = text;
		}
	}

	private bool IsValidFieldIndex(int fieldIndex)
	{
		if (fieldIndex >= 0 && fieldIndex < _fieldControls.Count)
		{
			return true;
		}
		return false;
	}

	private bool IsValidSeparatorIndex(int separatorIndex)
	{
		if (separatorIndex >= 0 && separatorIndex < _separatorControls.Count)
		{
			return true;
		}
		return false;
	}

	private void LayoutControls()
	{
		SuspendLayout();
		int num = base.Width - MinimumSize.Width;
		int num2 = 2 * FieldCount;
		int num3 = num / num2;
		int num4 = num % num2;
		int[] array = new int[num2];
		for (int i = 0; i < num2; i++)
		{
			array[i] = num3;
			if (i < num4)
			{
				array[i]++;
			}
		}
		int num5 = 0;
		int num6 = 0;
		switch (BorderStyle)
		{
		case BorderStyle.Fixed3D:
			num5 = Fixed3DOffset.Width;
			num6 = Fixed3DOffset.Height;
			break;
		case BorderStyle.FixedSingle:
			num5 = FixedSingleOffset.Width;
			num6 = FixedSingleOffset.Height;
			break;
		}
		for (int j = 0; j < FieldCount; j++)
		{
			_separatorControls[j].Location = new Point(num5, num6);
			num5 += _separatorControls[j].Width;
			num5 += array[2 * j];
			_fieldControls[j].Location = new Point(num5, num6);
			num5 += _fieldControls[j].Width;
			num5 += array[2 * (FieldCount - j) - 1];
		}
		_separatorControls[FieldCount].Location = new Point(num5, num6);
		ResumeLayout(performLayout: false);
	}

	private void OnFieldChanged(object sender, FieldChangedEventArgs e)
	{
		if (this.FieldChangedEvent != null)
		{
			this.FieldChangedEvent(this, e);
		}
		OnTextChanged(EventArgs.Empty);
	}

	private void OnFieldGotFocus(object sender, EventArgs e)
	{
		if (!_focused)
		{
			_focused = true;
			base.OnGotFocus(e);
		}
	}

	private void OnFieldKeyDown(object sender, KeyEventArgs e)
	{
		OnKeyDown(e);
	}

	private void OnFieldKeyPressed(object sender, KeyPressEventArgs e)
	{
		OnKeyPress(e);
	}

	private void OnFieldKeyUp(object sender, KeyEventArgs e)
	{
		OnKeyUp(e);
	}

	private void OnFieldLostFocus(object sender, EventArgs e)
	{
		if (!Focused)
		{
			base.OnLostFocus(EventArgs.Empty);
			_focused = false;
		}
	}

	private void OnFieldPreviewKeyDown(object sender, PreviewKeyDownEventArgs e)
	{
		OnPreviewKeyDown(e);
	}

	private void OnFieldSizeChanged(object sender, EventArgs e)
	{
		AdjustSize();
		Invalidate();
	}

	private void OnFieldValidated(object sender, FieldValidatedEventArgs e)
	{
		if (this.FieldValidatedEvent != null)
		{
			this.FieldValidatedEvent(this, e);
		}
	}

	private void OnFocusCeded(object sender, CedeFocusEventArgs e)
	{
		switch (e.Action)
		{
		case Action.Home:
			_fieldControls[0].TakeFocus(Action.Home);
			return;
		case Action.End:
			_fieldControls[FieldCount - 1].TakeFocus(Action.End);
			return;
		case Action.Trim:
			if (e.FieldIndex != 0)
			{
				_fieldControls[e.FieldIndex - 1].TakeFocus(Action.Trim);
			}
			return;
		}
		if ((e.Direction != Direction.Reverse || e.FieldIndex != 0) && (e.Direction != 0 || e.FieldIndex != FieldCount - 1))
		{
			int fieldIndex = e.FieldIndex;
			fieldIndex = ((e.Direction != 0) ? (fieldIndex - 1) : (fieldIndex + 1));
			_fieldControls[fieldIndex].TakeFocus(e.Direction, e.Selection);
		}
	}

	private void OnSeparatorMouseEvent(object sender, SeparatorMouseEventArgs e)
	{
		if (e.SeparatorIndex == 0)
		{
			_fieldControls[0].TakeFocus(Direction.Forward, Selection.None);
			return;
		}
		if (e.SeparatorIndex == FieldCount)
		{
			_fieldControls[FieldCount - 1].TakeFocus(Direction.Reverse, Selection.None);
			return;
		}
		Point location = PointToClient(e.Location);
		HandleMouseDown(location);
	}

	private void OnSeparatorSizeChanged(object sender, EventArgs e)
	{
		AdjustSize();
		Invalidate();
	}

	private void OnSubControlClicked(object sender, EventArgs e)
	{
		OnClick(e);
	}

	private void OnSubControlDoubleClicked(object sender, EventArgs e)
	{
		OnDoubleClick(e);
	}

	private void OnSubControlMouseClicked(object sender, MouseEventArgs e)
	{
		OnMouseClick(e);
	}

	private void OnSubControlMouseDoubleClicked(object sender, MouseEventArgs e)
	{
		OnMouseDoubleClick(e);
	}

	private void OnSubControlMouseEntered(object sender, EventArgs e)
	{
		OnMouseEnter(e);
	}

	private void OnSubControlMouseHovered(object sender, EventArgs e)
	{
		OnMouseHover(e);
	}

	private void OnSubControlMouseLeft(object sender, EventArgs e)
	{
		OnMouseLeave(e);
	}

	private void OnSubControlMouseMoved(object sender, MouseEventArgs e)
	{
		OnMouseMove(e);
	}

	private void Parse(string text)
	{
		Clear();
		if (text == null)
		{
			return;
		}
		StringBuilder stringBuilder = new StringBuilder();
		for (int i = 0; i < FieldCount; i++)
		{
			stringBuilder.Append(_separatorControls[i].RegExString);
			stringBuilder.Append("(");
			stringBuilder.Append(_fieldControls[i].RegExString);
			stringBuilder.Append(")");
		}
		stringBuilder.Append(_separatorControls[FieldCount].RegExString);
		Match match = new Regex(stringBuilder.ToString()).Match(text);
		if (match.Success && match.Groups.Count == FieldCount + 1)
		{
			for (int j = 0; j < FieldCount; j++)
			{
				_fieldControls[j].Text = match.Groups[j + 1].Value;
			}
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && !_referenceTextBox.IsDisposed)
		{
			_referenceTextBox.Dispose();
		}
		base.Dispose(disposing);
	}
}
