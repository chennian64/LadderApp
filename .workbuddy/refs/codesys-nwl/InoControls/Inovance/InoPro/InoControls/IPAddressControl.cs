using System;
using System.ComponentModel;
using System.Drawing;
using System.Globalization;
using System.Text;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

[DefaultBindingProperty("AddressBytes")]
[Designer(typeof(IPAddressControlDesigner))]
public class IPAddressControl : UserControl, INotifyPropertyChanged
{
	private bool _backColorChanged;

	private BorderStyle _borderStyle = BorderStyle.Fixed3D;

	private DotControl[] _dotControls = new DotControl[3];

	private FieldControl[] _fieldControls = new FieldControl[4];

	private bool _readOnly;

	private TextBox _referenceTextBox = new TextBox();

	private Size Fixed3DOffset = new Size(3, 3);

	private Size FixedSingleOffset = new Size(2, 2);

	public const int NumberOfFields = 4;

	private IContainer components;

	public byte[] AddressBytes
	{
		get
		{
			return GetAddressBytes();
		}
		set
		{
			SetAddressBytes(value);
		}
	}

	[DefaultValue(true)]
	public override bool AutoSize
	{
		get
		{
			return base.AutoSize;
		}
		set
		{
			base.AutoSize = value;
			if (AutoSize)
			{
				AdjustSize();
			}
		}
	}

	public int Baseline
	{
		get
		{
			int num = GetTextMetrics(base.Handle, Font).tmAscent + 1;
			BorderStyle borderStyle = BorderStyle;
			if (borderStyle != BorderStyle.FixedSingle)
			{
				if (borderStyle == BorderStyle.Fixed3D)
				{
					num += Fixed3DOffset.Height;
				}
				return num;
			}
			return num + FixedSingleOffset.Height;
		}
	}

	public bool Blank
	{
		get
		{
			FieldControl[] fieldControls = _fieldControls;
			for (int i = 0; i < fieldControls.Length; i++)
			{
				if (!fieldControls[i].Blank)
				{
					return false;
				}
			}
			return true;
		}
	}

	[DefaultValue(2)]
	public new BorderStyle BorderStyle
	{
		get
		{
			return _borderStyle;
		}
		set
		{
			_borderStyle = value;
			AdjustSize();
			Invalidate();
		}
	}

	public override bool Focused
	{
		get
		{
			FieldControl[] fieldControls = _fieldControls;
			for (int i = 0; i < fieldControls.Length; i++)
			{
				if (fieldControls[i].Focused)
				{
					return true;
				}
			}
			return false;
		}
	}

	public override Size MinimumSize => CalculateMinimumSize();

	public bool ReadOnly
	{
		get
		{
			return _readOnly;
		}
		set
		{
			_readOnly = value;
			FieldControl[] fieldControls = _fieldControls;
			for (int i = 0; i < fieldControls.Length; i++)
			{
				fieldControls[i].ReadOnly = _readOnly;
			}
			DotControl[] dotControls = _dotControls;
			for (int i = 0; i < dotControls.Length; i++)
			{
				dotControls[i].ReadOnly = _readOnly;
			}
			Invalidate();
		}
	}

	[Browsable(true)]
	public override string Text
	{
		get
		{
			StringBuilder stringBuilder = new StringBuilder();
			for (int i = 0; i < _fieldControls.Length; i++)
			{
				stringBuilder.Append(_fieldControls[i].Text);
				if (i < _dotControls.Length)
				{
					stringBuilder.Append(_dotControls[i].Text);
				}
			}
			return stringBuilder.ToString();
		}
		set
		{
			Parse(value);
		}
	}

	public event EventHandler<FieldChangedEventArgs> FieldChangedEvent;

	public event PropertyChangedEventHandler PropertyChanged;

	public IPAddressControl()
	{
		FieldChangedEvent += delegate
		{
			if (this.PropertyChanged != null)
			{
				this.PropertyChanged(this, new PropertyChangedEventArgs("AddressBytes"));
			}
		};
		BackColor = SystemColors.Window;
		ResetBackColorChanged();
		for (int i = 0; i < _fieldControls.Length; i++)
		{
			_fieldControls[i] = new FieldControl();
			_fieldControls[i].CedeFocusEvent += OnCedeFocus;
			_fieldControls[i].FieldId = i;
			_fieldControls[i].Name = "FieldControl" + i.ToString(CultureInfo.InvariantCulture);
			_fieldControls[i].Parent = this;
			_fieldControls[i].TextChangedEvent += OnFieldTextChanged;
			base.Controls.Add(_fieldControls[i]);
			if (i < 3)
			{
				_dotControls[i] = new DotControl();
				_dotControls[i].Name = "DotControl" + i.ToString(CultureInfo.InvariantCulture);
				_dotControls[i].Parent = this;
				base.Controls.Add(_dotControls[i]);
			}
		}
		InitializeComponent();
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.ContainerControl, value: true);
		SetStyle(ControlStyles.OptimizedDoubleBuffer, value: true);
		SetStyle(ControlStyles.ResizeRedraw, value: true);
		SetStyle(ControlStyles.Selectable, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
		_referenceTextBox.AutoSize = true;
		base.Size = MinimumSize;
		AutoSize = true;
		base.ImeMode = ImeMode.Disable;
		base.DragEnter += IPAddressControl_DragEnter;
		base.DragDrop += IPAddressControl_DragDrop;
	}

	private void AdjustSize()
	{
		Size minimumSize = MinimumSize;
		if (base.Size.Width > minimumSize.Width)
		{
			minimumSize.Width = base.Size.Width;
		}
		if (base.Size.Height > minimumSize.Height)
		{
			minimumSize.Height = base.Size.Height;
		}
		if (AutoSize)
		{
			base.Size = new Size(MinimumSize.Width, MinimumSize.Height);
		}
		else
		{
			base.Size = minimumSize;
		}
		LayoutControls();
	}

	private Size CalculateMinimumSize()
	{
		Size result = new Size(0, 0);
		FieldControl[] fieldControls = _fieldControls;
		foreach (FieldControl fieldControl in fieldControls)
		{
			result.Width += fieldControl.Size.Width;
			result.Height = Math.Max(result.Height, fieldControl.Size.Height);
		}
		DotControl[] dotControls = _dotControls;
		foreach (DotControl dotControl in dotControls)
		{
			result.Width += dotControl.Size.Width;
			result.Height = Math.Max(result.Height, dotControl.Size.Height);
		}
		BorderStyle borderStyle = BorderStyle;
		if (borderStyle != BorderStyle.FixedSingle)
		{
			if (borderStyle == BorderStyle.Fixed3D)
			{
				result.Width += 6;
				result.Height += GetSuggestedHeight() - result.Height;
			}
			return result;
		}
		result.Width += 4;
		result.Height += GetSuggestedHeight() - result.Height;
		return result;
	}

	public void Clear()
	{
		FieldControl[] fieldControls = _fieldControls;
		for (int i = 0; i < fieldControls.Length; i++)
		{
			fieldControls[i].Clear();
		}
	}

	public byte[] GetAddressBytes()
	{
		byte[] array = new byte[4];
		for (int i = 0; i < 4; i++)
		{
			array[i] = _fieldControls[i].Value;
		}
		return array;
	}

	private int GetSuggestedHeight()
	{
		_referenceTextBox.BorderStyle = BorderStyle;
		_referenceTextBox.Font = Font;
		return _referenceTextBox.Height;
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

	private void IPAddressControl_DragDrop(object sender, DragEventArgs e)
	{
		Text = e.Data.GetData(DataFormats.Text).ToString();
	}

	private void IPAddressControl_DragEnter(object sender, DragEventArgs e)
	{
		if (e.Data.GetDataPresent(DataFormats.Text))
		{
			e.Effect = DragDropEffects.Copy;
		}
		else
		{
			e.Effect = DragDropEffects.None;
		}
	}

	private void LayoutControls()
	{
		SuspendLayout();
		int num = base.Size.Width - MinimumSize.Width;
		int num2 = _fieldControls.Length + _dotControls.Length + 1;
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
		case BorderStyle.FixedSingle:
			num5 = FixedSingleOffset.Width;
			num6 = FixedSingleOffset.Height;
			break;
		case BorderStyle.Fixed3D:
			num5 = Fixed3DOffset.Width;
			num6 = Fixed3DOffset.Height;
			break;
		}
		int num7 = 0;
		num5 += array[num7++];
		for (int j = 0; j < _fieldControls.Length; j++)
		{
			_fieldControls[j].Location = new Point(num5, num6);
			num5 += _fieldControls[j].Size.Width;
			if (j < _dotControls.Length)
			{
				num5 += array[num7++];
				_dotControls[j].Location = new Point(num5, num6);
				num5 += _dotControls[j].Size.Width;
				num5 += array[num7++];
			}
		}
		ResumeLayout(performLayout: false);
	}

	protected override void OnBackColorChanged(EventArgs e)
	{
		base.OnBackColorChanged(e);
		_backColorChanged = true;
	}

	private void OnCedeFocus(object sender, CedeFocusEventArgs e)
	{
		if ((e.Direction != Direction.Reverse || e.FieldId != 0) && (e.Direction != 0 || e.FieldId != 3))
		{
			int fieldId = e.FieldId;
			fieldId = ((e.Direction != 0) ? (fieldId - 1) : (fieldId + 1));
			_fieldControls[fieldId].TakeFocus(e.Direction, e.Selection);
		}
	}

	private void OnFieldTextChanged(object sender, TextChangedEventArgs e)
	{
		if (this.FieldChangedEvent != null)
		{
			FieldChangedEventArgs e2 = new FieldChangedEventArgs
			{
				FieldId = e.FieldId,
				Text = e.Text
			};
			this.FieldChangedEvent(this, e2);
		}
		OnTextChanged(EventArgs.Empty);
	}

	protected override void OnFontChanged(EventArgs e)
	{
		base.OnFontChanged(e);
		AdjustSize();
	}

	protected override void OnGotFocus(EventArgs e)
	{
		base.OnGotFocus(e);
		_fieldControls[0].TakeFocus(Direction.Forward, SelectionMode.All);
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		Color color = BackColor;
		if (!_backColorChanged && (!base.Enabled || ReadOnly))
		{
			color = SystemColors.Control;
		}
		e.Graphics.FillRectangle(new SolidBrush(color), base.ClientRectangle);
		Rectangle bounds = new Rectangle(base.ClientRectangle.Left, base.ClientRectangle.Top, base.ClientRectangle.Width - 1, base.ClientRectangle.Height - 1);
		switch (BorderStyle)
		{
		case BorderStyle.FixedSingle:
			ControlPaint.DrawBorder(e.Graphics, base.ClientRectangle, SystemColors.WindowFrame, ButtonBorderStyle.Solid);
			break;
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
		}
	}

	protected override void OnSizeChanged(EventArgs e)
	{
		base.OnSizeChanged(e);
		AdjustSize();
	}

	private void Parse(string text)
	{
		Clear();
		int num = 0;
		int num2 = 0;
		for (num2 = 0; num2 < _dotControls.Length; num2++)
		{
			int num3 = text.IndexOf(_dotControls[num2].Text, num);
			if (num3 < 0)
			{
				break;
			}
			_fieldControls[num2].Text = text.Substring(num, num3 - num);
			num = num3 + _dotControls[num2].Text.Length;
		}
		_fieldControls[num2].Text = text.Substring(num);
	}

	private void ResetBackColorChanged()
	{
		_backColorChanged = false;
	}

	public void SetAddressBytes(byte[] bytes)
	{
		Clear();
		int num = Math.Min(4, bytes.Length);
		for (int i = 0; i < num; i++)
		{
			_fieldControls[i].Text = bytes[i].ToString(CultureInfo.InvariantCulture);
		}
	}

	public void SetFieldFocus(int fieldId)
	{
		if (fieldId >= 0 && fieldId < 4)
		{
			_fieldControls[fieldId].TakeFocus(Direction.Forward, SelectionMode.All);
		}
	}

	public void SetFieldRange(int fieldId, byte rangeLower, byte rangeUpper)
	{
		if (fieldId >= 0 && fieldId < 4)
		{
			_fieldControls[fieldId].RangeLower = rangeLower;
			_fieldControls[fieldId].RangeUpper = rangeUpper;
		}
	}

	public override string ToString()
	{
		StringBuilder stringBuilder = new StringBuilder();
		for (int i = 0; i < 4; i++)
		{
			stringBuilder.Append(_fieldControls[i].ToString());
			if (i < _dotControls.Length)
			{
				stringBuilder.Append(_dotControls[i].ToString());
			}
		}
		return stringBuilder.ToString();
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
		this.components = new System.ComponentModel.Container();
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
	}
}
