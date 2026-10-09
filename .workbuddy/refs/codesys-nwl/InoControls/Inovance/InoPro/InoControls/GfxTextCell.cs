using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class GfxTextCell : GfxCell
{
	protected StringAlignment _alignment = StringAlignment.Center;

	private bool _bEditable = true;

	private WeakMulticastDelegate _ehAfterEdit;

	private WeakMulticastDelegate _ehAlignmentChanged;

	private WeakMulticastDelegate _ehBeforeEdit;

	private WeakMulticastDelegate _ehEditableChanged;

	protected StringFormat _format;

	private TextBox _inlineTextBox;

	public StringAlignment Alignment
	{
		get
		{
			return _alignment;
		}
		set
		{
			if (value != _alignment)
			{
				_alignment = value;
				_format = null;
				OnAlignmentChanged(EventArgs.Empty);
			}
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public bool Editable
	{
		get
		{
			return _bEditable;
		}
		set
		{
			if (value != _bEditable)
			{
				_bEditable = value;
				OnEditableChanged(EventArgs.Empty);
			}
		}
	}

	public Control InlineTextBox => _inlineTextBox;

	public override Size PreferredSize
	{
		get
		{
			using Graphics graphics = base.Control.CreateGraphics();
			return graphics.MeasureString(base.Text, base.Font, -1).ToSize();
		}
	}

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public bool Wrap
	{
		get
		{
			InitFormat();
			return (_format.FormatFlags & StringFormatFlags.NoWrap) == 0;
		}
		set
		{
			InitFormat();
			if (value)
			{
				_format.FormatFlags &= ~StringFormatFlags.NoWrap;
			}
			else
			{
				_format.FormatFlags |= StringFormatFlags.NoWrap;
			}
		}
	}

	public event CancelEventHandler AfterEdit
	{
		add
		{
			_ehAfterEdit = WeakMulticastDelegate.CombineUnique(_ehAfterEdit, value);
		}
		remove
		{
			_ehAfterEdit = WeakMulticastDelegate.Remove(_ehAfterEdit, value);
		}
	}

	public event EventHandler AlignmentChanged
	{
		add
		{
			_ehAlignmentChanged = WeakMulticastDelegate.CombineUnique(_ehAlignmentChanged, value);
		}
		remove
		{
			_ehAlignmentChanged = WeakMulticastDelegate.Remove(_ehAlignmentChanged, value);
		}
	}

	public event CancelEventHandler BeforeEdit
	{
		add
		{
			_ehBeforeEdit = WeakMulticastDelegate.CombineUnique(_ehBeforeEdit, value);
		}
		remove
		{
			_ehBeforeEdit = WeakMulticastDelegate.Remove(_ehBeforeEdit, value);
		}
	}

	public event EventHandler EditableChanged
	{
		add
		{
			_ehEditableChanged = WeakMulticastDelegate.CombineUnique(_ehEditableChanged, value);
		}
		remove
		{
			_ehEditableChanged = WeakMulticastDelegate.Remove(_ehEditableChanged, value);
		}
	}

	public virtual bool BeginEdit()
	{
		if (EndEdit(bCancel: false) && Editable)
		{
			CancelEventArgs cancelEventArgs = new CancelEventArgs();
			OnBeforeEdit(cancelEventArgs);
			if (cancelEventArgs.Cancel)
			{
				return false;
			}
			if (base.Control != null)
			{
				_inlineTextBox = new TextBox();
				_inlineTextBox.BorderStyle = BorderStyle.None;
				_inlineTextBox.Bounds = base.Control.RectangleToControl(base.AbsoluteBounds);
				_inlineTextBox.Font = base.Font;
				_inlineTextBox.ForeColor = base.ForeColor;
				_inlineTextBox.BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
				_inlineTextBox.Text = base.Text;
				base.Control.Controls.Add(_inlineTextBox);
				_inlineTextBox.SelectAll();
				_inlineTextBox.Focus();
				_inlineTextBox.KeyDown += OnInlineTextBoxKeyDown;
				base.Control.FocusChanged += OnControlFocusChanged;
				return true;
			}
		}
		return false;
	}

	public virtual bool EndEdit(bool bCancel)
	{
		string text = null;
		if (_inlineTextBox != null && base.Control != null)
		{
			if (!bCancel)
			{
				CancelEventArgs cancelEventArgs = new CancelEventArgs();
				OnAfterEdit(cancelEventArgs);
				if (cancelEventArgs.Cancel)
				{
					return false;
				}
				text = _inlineTextBox.Text;
			}
			_inlineTextBox.KeyDown -= OnInlineTextBoxKeyDown;
			base.Control.FocusChanged -= OnControlFocusChanged;
			base.Control.Controls.Remove(_inlineTextBox);
			base.Control.Focus();
			_inlineTextBox = null;
		}
		if (text != null)
		{
			base.Text = text;
		}
		return true;
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		return measurementGraphics.MeasureString(base.Text, base.Font).ToSize();
	}

	protected void InitFormat()
	{
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.LineAlignment = StringAlignment.Center;
			_format.Trimming = StringTrimming.EllipsisCharacter;
		}
	}

	protected virtual void OnAfterEdit(CancelEventArgs e)
	{
		if (_ehAfterEdit != null)
		{
			object[] args = new object[2] { this, e };
			_ehAfterEdit.Invoke(args);
		}
	}

	protected virtual void OnAlignmentChanged(EventArgs e)
	{
		if (_ehAlignmentChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehAlignmentChanged.Invoke(args);
		}
	}

	protected virtual void OnBeforeEdit(CancelEventArgs e)
	{
		if (_ehBeforeEdit != null)
		{
			object[] args = new object[2] { this, e };
			_ehBeforeEdit.Invoke(args);
		}
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		if (base.Focused)
		{
			BeginEdit();
		}
	}

	private void OnControlFocusChanged(object sender, EventArgs e)
	{
		if (!base.Focused)
		{
			EndEdit(bCancel: false);
		}
	}

	protected virtual void OnEditableChanged(EventArgs e)
	{
		if (_ehEditableChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehEditableChanged.Invoke(args);
		}
	}

	private void OnInlineTextBoxKeyDown(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Return)
		{
			EndEdit(bCancel: false);
		}
		else if (e.KeyCode == Keys.Escape)
		{
			EndEdit(bCancel: true);
		}
	}

	private void OnInlineTextBoxLostFocus(object sender, EventArgs e)
	{
		EndEdit(bCancel: false);
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.Blue : base.ForeColor);
		InitFormat();
		using (Brush brush2 = new SolidBrush(color))
		{
			using (Brush brush = new SolidBrush(base.BackColor))
			{
				e.Graphics.FillRectangle(brush, base.AbsoluteBounds);
			}
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Width += 5;
			e.Graphics.DrawString(base.Text, base.Font, brush2, absoluteBounds, _format);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(1, 1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds2, color, base.BackColor);
		}
	}
}
