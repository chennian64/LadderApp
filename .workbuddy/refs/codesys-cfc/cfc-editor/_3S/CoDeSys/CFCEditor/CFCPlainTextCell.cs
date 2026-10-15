#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Text;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPlainTextCell : CFCTextCell, ICFCPlainTextCell, ICFCTextCell, ICFCCell, IGfxCell
{
	private TextBox _textBox;

	private bool _multiline;

	private bool _hasFrame;

	private string _defaultText;

	private StringFormat _stringFormat;

	public override StringFormat StringFormat => _stringFormat;

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public override Size PreferredSize
	{
		get
		{
			GfxEdControl control = base.Control;
			if (control != null)
			{
				using (Graphics graphics = control.CreateGraphics())
				{
					return graphics.MeasureString(base.Text, base.Font, -1, _stringFormat).ToSize();
				}
			}
			return base.Size;
		}
	}

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect
	{
		get
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
			if (val == null)
			{
				return false;
			}
			return val.Modifiable;
		}
	}

	public override int SelectionStart
	{
		get
		{
			if (_textBox != null)
			{
				return _textBox.SelectionStart;
			}
			return 0;
		}
	}

	public override int SelectionLength
	{
		get
		{
			if (_textBox != null)
			{
				return _textBox.SelectionLength;
			}
			return base.Text.Length;
		}
	}

	public CFCPlainTextCell(GfxEdAdapter adapter, long nItemId, bool multiline, bool hasFrame, StringAlignment alignment, string defaultText)
		: base(adapter, nItemId)
	{
		ICFCItem obj = adapter.Host.ImplementationObject.Find(nItemId);
		ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
		Debug.Assert(val != null);
		base.Text = val.Text;
		_multiline = multiline;
		_hasFrame = hasFrame;
		_defaultText = defaultText;
		_stringFormat = new StringFormat(StringFormat.GenericDefault);
		_stringFormat.Alignment = alignment;
		_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		_stringFormat.LineAlignment = StringAlignment.Center;
		_stringFormat.Trimming = StringTrimming.EllipsisCharacter;
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		return measurementGraphics.MeasureString(base.Text, base.Font).ToSize();
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		using (Brush brush = new SolidBrush(base.Selected ? base.SelectedBackColor : base.BackColor))
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			if (_hasFrame)
			{
				absoluteBounds.X++;
				absoluteBounds.Y++;
				absoluteBounds.Width -= 2;
				absoluteBounds.Height -= 2;
			}
			e.Graphics.FillRectangle(brush, absoluteBounds);
		}
		using Brush brush2 = new SolidBrush(base.Selected ? base.SelectedDarkBackColor : base.ForeColor);
		string text = base.Text;
		if (string.IsNullOrEmpty(text) && !string.IsNullOrEmpty(_defaultText))
		{
			text = _defaultText;
		}
		e.Graphics.DrawString(text, base.Font, brush2, base.AbsoluteBounds, _stringFormat);
	}

	protected override void OnClick(EventArgs e)
	{
		if (base.Adapter.InlineMonitoring == null && !base.Adapter.ReadOnly)
		{
			base.OnClick(e);
			if (base.Selected)
			{
				BeginEdit();
			}
		}
	}

	public bool BeginEdit()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		if (!EndEdit(bCancel: false, bByKeyboard: false))
		{
			return false;
		}
		if (((ICFCText)base.Adapter.Host.ImplementationObject.Find(base.ItemId)).Modifiable)
		{
			CancelEventArgs cancelEventArgs = new CancelEventArgs();
			OnBeforeEdit(cancelEventArgs);
			if (cancelEventArgs.Cancel)
			{
				return false;
			}
			if (base.Control != null)
			{
				Font font = base.Font;
				if (base.Control.ZoomFactor != 1f)
				{
					font = new Font(font.FontFamily, font.Size * base.Control.ZoomFactor, font.Style);
				}
				base.Control.RectangleToControl(base.AbsoluteBounds);
				_textBox = new TextBox();
				_textBox.AcceptsReturn = true;
				_textBox.AcceptsTab = false;
				_textBox.BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
				_textBox.Font = font;
				_textBox.ForeColor = base.ForeColor;
				_textBox.Multiline = _multiline;
				_textBox.WordWrap = false;
				_textBox.Text = base.Text;
				_textBox.KeyDown += OnTextBoxKeyDown;
				_textBox.TextChanged += OnTextBoxTextChanged;
				base.Control.Controls.Add(_textBox);
				AdaptTextBoxBounds();
				_textBox.Focus();
				base.Control.FocusChanged += OnControlFocusChanged;
				if (_multiline)
				{
					Label label = new Label();
					label.Text = Strings.PressCtrlEnterForANewLine;
					label.BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
					label.ForeColor = Color.DarkGray;
					label.AutoSize = true;
					label.TextAlign = ContentAlignment.BottomRight;
					label.Font = base.Control.Font;
					label.Dock = DockStyle.Bottom;
					_textBox.Controls.Add(label);
				}
				return true;
			}
		}
		return false;
	}

	private void AdaptTextBoxBounds()
	{
		if (_textBox == null || !_textBox.IsHandleCreated)
		{
			return;
		}
		using Graphics graphics = _textBox.CreateGraphics();
		Size size = graphics.MeasureString(_textBox.Text, _textBox.Font).ToSize();
		size.Width = Math.Max(size.Width, graphics.MeasureString(Strings.PressCtrlEnterForANewLine, _textBox.Font).ToSize().Width) + 32;
		if (_multiline)
		{
			size.Height = GetLineCount(_textBox.Text) * base.Adapter.GridSize + 48;
		}
		else
		{
			size.Height = base.Adapter.GridSize;
		}
		Point location = base.Control.PointToControl(base.AbsoluteLocation);
		_textBox.Bounds = new Rectangle(location, size);
	}

	private static int GetLineCount(string stText)
	{
		int num = 1;
		for (int i = 0; i < stText.Length; i++)
		{
			if (stText[i] == '\n')
			{
				num++;
			}
		}
		return num;
	}

	public override bool BeginEdit(char cInitial)
	{
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(_textBox != null);
				_textBox.Text = new string(cInitial, 1);
				_textBox.Select(1, 0);
				return true;
			}
			return false;
		}
		catch
		{
			return false;
		}
	}

	public override bool BeginEdit(int nSelectionStart, int nSelectionLength)
	{
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(_textBox != null);
				_textBox.Select(nSelectionStart, nSelectionLength);
				return true;
			}
			return false;
		}
		catch
		{
			return false;
		}
	}

	public override bool EndEdit(bool bCancel, bool bByKeyboard)
	{
		//IL_00e1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e7: Expected O, but got Unknown
		string text = null;
		if (_textBox != null && base.Control != null)
		{
			bool containsFocus = _textBox.ContainsFocus;
			GfxEdControl control = base.Control;
			Debug.Assert(control != null);
			control.FocusChanged -= OnControlFocusChanged;
			control.Controls.Remove(_textBox);
			if (containsFocus)
			{
				control.Focus();
			}
			text = _textBox.Text;
			_textBox.KeyDown -= OnTextBoxKeyDown;
			_textBox.TextChanged -= OnTextBoxTextChanged;
			_textBox = null;
			if (bByKeyboard && base.Selected && base.Parent != null)
			{
				base.Selected = false;
				base.Parent.Selected = true;
			}
			ICFCText val = (ICFCText)base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			if (!bCancel && text != val.Text)
			{
				AfterEditCancelEventArgs afterEditCancelEventArgs = new AfterEditCancelEventArgs(text);
				OnAfterEdit(afterEditCancelEventArgs);
				if (afterEditCancelEventArgs.Cancel)
				{
					return false;
				}
			}
		}
		if (text != null && !bCancel)
		{
			base.Text = text;
		}
		OnEditDone(EventArgs.Empty);
		return true;
	}

	public override void DoEdit(string stNewText)
	{
		if (BeginEdit())
		{
			Debug.Assert(_textBox != null);
			_textBox.Text = stNewText;
			EndEdit(bCancel: false, bByKeyboard: false);
		}
	}

	private void OnControlFocusChanged(object sender, EventArgs e)
	{
		if (!base.Focused)
		{
			EndEdit(bCancel: false, bByKeyboard: false);
		}
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		return base.Parent as CFCBasicElementCell;
	}

	private void OnTextBoxKeyDown(object sender, KeyEventArgs e)
	{
		switch (e.KeyCode)
		{
		case Keys.Return:
			if ((e.Modifiers & Keys.Control) == 0)
			{
				EndEdit(bCancel: false, bByKeyboard: true);
			}
			break;
		case Keys.Escape:
			EndEdit(bCancel: true, bByKeyboard: true);
			break;
		}
	}

	private void OnTextBoxTextChanged(object sender, EventArgs e)
	{
		AdaptTextBoxBounds();
	}

	[SpecialName]
	Rectangle IGfxCell.get_Bounds()
	{
		return base.Bounds;
	}

	[SpecialName]
	string IGfxCell.get_Text()
	{
		return base.Text;
	}

	[SpecialName]
	bool IGfxCell.get_Enabled()
	{
		return base.Enabled;
	}

	[SpecialName]
	bool IGfxCell.get_Visible()
	{
		return base.Visible;
	}

	void IGfxCell.Focus()
	{
		Focus();
	}
}
