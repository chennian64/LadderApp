#define DEBUG
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Text;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLTextCell : AbstractNWLTextCell, INWLDragCell, INWLDropCell, IHasRelatedCell, IHasRelatedMonitoringCell
{
	private Panel _panel;

	private ISingleLineIECTextEditor2 _editor;

	private TextCellContext _context;

	private Button _button;

	protected bool _bMultiLine;

	protected TextBox _textEditor;

	private Control _control;

	private int _iHeight;

	private bool _bIsILLine;

	private static readonly StringFormat s_stringFormat;

	private NWLMonitoringTextCell _monitoringTextCell;

	private bool _bAutoTextPrepared;

	private LList<PageBreakLabel> _pageBreakLabels = new LList<PageBreakLabel>();

	private bool _bHighlight;

	private static readonly string ST_BUTTONTEXT;

	public bool IsInEditMode { get; protected set; }

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public override bool UserCanSelect => true;

	public override Size PreferredSize
	{
		get
		{
			GfxEdControl control = base.Control;
			if (control != null)
			{
				using (Graphics graphics = control.CreateGraphics())
				{
					Size result = graphics.MeasureString(base.Text, base.Font, -1, s_stringFormat).ToSize();
					result.Width += 5;
					return result;
				}
			}
			return base.Size;
		}
	}

	public int TextLength
	{
		get
		{
			if (InlineEditor != null && !_bMultiLine)
			{
				return InlineEditor.Text.Length;
			}
			if (_textEditor != null && _bMultiLine)
			{
				return _textEditor.Text.Length;
			}
			return base.Text.Length;
		}
	}

	public int SelectionStart
	{
		get
		{
			if (InlineEditor != null && !_bMultiLine)
			{
				return InlineEditor.SelectionStart;
			}
			if (_textEditor != null && _bMultiLine)
			{
				return _textEditor.SelectionStart;
			}
			return 0;
		}
	}

	public int SelectionLength
	{
		get
		{
			if (InlineEditor != null && !_bMultiLine)
			{
				return InlineEditor.SelectionLength;
			}
			if (_textEditor != null && _bMultiLine)
			{
				return _textEditor.SelectionLength;
			}
			return base.Text.Length;
		}
	}

	public bool MultiLine
	{
		get
		{
			return _bMultiLine;
		}
		set
		{
			_bMultiLine = value;
		}
	}

	private ISingleLineIECTextEditor InlineEditor
	{
		get
		{
			if (_panel == null)
			{
				return null;
			}
			return (ISingleLineIECTextEditor)(object)_editor;
		}
	}

	public bool IsILLine
	{
		get
		{
			return _bIsILLine;
		}
		set
		{
			_bIsILLine = value;
		}
	}

	public bool Highlight
	{
		get
		{
			return _bHighlight;
		}
		set
		{
			_bHighlight = value;
		}
	}

	public Pos HiddenInsertion
	{
		get
		{
			return Pos.None;
		}
		set
		{
		}
	}

	public NWLMonitoringTextCell MonitoringCell
	{
		get
		{
			return _monitoringTextCell;
		}
		set
		{
			_monitoringTextCell = value;
		}
	}

	public AbstractNWLCell MainRelatedCell { get; set; }

	public bool AutoTextPrepared
	{
		get
		{
			return _bAutoTextPrepared;
		}
		set
		{
			_bAutoTextPrepared = value;
		}
	}

	public bool IsInstanceTextCell
	{
		get
		{
			if (_context != null)
			{
				return _context is BoxInstanceTextCellContext;
			}
			return false;
		}
	}

	static NWLTextCell()
	{
		ST_BUTTONTEXT = "...";
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Center;
		s_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		s_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		s_stringFormat.LineAlignment = StringAlignment.Center;
		s_stringFormat.Trimming = StringTrimming.None;
	}

	public void AddPageBreakLabel(PageBreakLabel pBL)
	{
		_pageBreakLabels.Add(pBL);
	}

	public void SetContext(TextCellContext context)
	{
		_context = context;
	}

	public override void GetLineByPosition(long nPosition, out int nLine, out int nLineStartOffset)
	{
		nLine = 0;
		nLineStartOffset = -1;
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		if (base.Selected)
		{
			BeginEdit();
		}
	}

	public override Size GetPreferredSize(Graphics measurementGraphics)
	{
		if (measurementGraphics == null)
		{
			throw new ArgumentNullException("measurementGraphics");
		}
		Size result = measurementGraphics.MeasureString(base.Text, base.Font).ToSize();
		result.Width += 5;
		return result;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		bool flag = base.BackColor == CommonDefinitions.SafetyRed;
		Color foreColor = base.ForeColor;
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		if (!base.Focused && _bHighlight)
		{
			e.Graphics.DrawRectangle(PaintObjects.GetAnyPen(Color.Lavender, 1), base.AbsoluteBounds);
		}
		InitFormat();
		Brush brush = PaintObjects.GetBrush(foreColor);
		if (base.Control.Parent is NWLEditor && ((NWLEditor)base.Control.Parent).CellUnderMouse == this)
		{
			color = Color.LightGray;
			if (flag)
			{
				brush = PaintObjects.GetBrush(Color.Red);
			}
		}
		e.Graphics.FillRectangle(PaintObjects.GetBrush(color), base.AbsoluteBounds);
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (base.Changed)
		{
			Pen thickPen = PaintObjects.GetThickPen(NWLOptions.Changed);
			e.Graphics.DrawRectangle(thickPen, absoluteBounds);
		}
		else if (base.Inserted)
		{
			Pen thickPen2 = PaintObjects.GetThickPen(NWLOptions.Inserted);
			e.Graphics.DrawRectangle(thickPen2, absoluteBounds);
		}
		if (base.BackColor == CommonDefinitions.SafetyStandardYellow && !base.Changed && !base.Inserted)
		{
			ControlPaint.DrawBorder(e.Graphics, base.AbsoluteBounds, CommonDefinitions.SafetyDarkYellow, ButtonBorderStyle.Solid);
		}
		if (_bMultiLine)
		{
			if (_bIgnoreStringFormat)
			{
				e.Graphics.DrawString(base.Text, base.Font, brush, absoluteBounds);
			}
			else
			{
				e.Graphics.DrawString(base.Text, base.Font, brush, absoluteBounds, _format);
			}
		}
		else if (_bIgnoreStringFormat)
		{
			e.Graphics.DrawString(base.Text, base.Font, brush, absoluteBounds);
		}
		else
		{
			e.Graphics.DrawString(base.Text, base.Font, brush, absoluteBounds, _format);
		}
		Color color2 = Color.Transparent;
		if (_bAdded)
		{
			color2 = base.Adapter.ColorAdded;
		}
		else if (_bInserted)
		{
			color2 = base.Adapter.ColorInserted;
		}
		else if (_bDeleted)
		{
			color2 = base.Adapter.ColorDeleted;
		}
		else if (_bChanged)
		{
			color2 = base.Adapter.ColorChanged;
		}
		else if (_bAccepted)
		{
			color2 = Color.Gold;
		}
		if (color2 != Color.Transparent)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(0, -1);
			e.Graphics.DrawRectangle(PaintObjects.GetThickPen(color2), absoluteBounds2);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds3 = base.AbsoluteBounds;
			absoluteBounds3.Inflate(-1, -1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds3, foreColor, color);
			if (flag)
			{
				brush = PaintObjects.GetBrush(Color.Red);
			}
		}
		DrawMessageIndication(e.Graphics);
		foreach (PageBreakLabel pageBreakLabel in _pageBreakLabels)
		{
			Common.DrawPageBreakLabel(e.Graphics, pageBreakLabel._stLabel, new Point(pageBreakLabel._iPosition, base.AbsoluteBounds.Top + base.AbsoluteBounds.Height), pageBreakLabel._bLeftToRight);
		}
	}

	private int CountLines(string st)
	{
		if (st == null)
		{
			return 1;
		}
		int num = st.IndexOf("\r\n", 0);
		int num2 = 1;
		while (num >= 0)
		{
			num2++;
			num = st.IndexOf("\r\n", num + 1);
		}
		return num2;
	}

	public override bool BeginEdit()
	{
		//IL_03f1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0418: Unknown result type (might be due to invalid IL or missing references)
		//IL_0588: Unknown result type (might be due to invalid IL or missing references)
		//IL_0592: Expected O, but got Unknown
		//IL_0571: Unknown result type (might be due to invalid IL or missing references)
		//IL_057b: Expected O, but got Unknown
		if (!EndEdit(bCancel: false))
		{
			return false;
		}
		if (Editable)
		{
			CancelEventArgs cancelEventArgs = new CancelEventArgs();
			OnBeforeEdit(cancelEventArgs);
			if (cancelEventArgs.Cancel)
			{
				return false;
			}
			if (base.Control != null)
			{
				IsInEditMode = true;
				bool flag = _context != null && _context.bInputAssistant && !_context._bNoHelpButton;
				if (flag && _context is LabelTextCellContext && base.Control.Parent is NWLEditor nWLEditor)
				{
					nWLEditor.SaveItself(bCommit: true, bUpdateSymbolInfo: false);
				}
				Rectangle rectangle = base.Control.RectangleToControl(base.AbsoluteBounds);
				_iHeight = base.AbsoluteBounds.Height / CountLines(base.Text);
				_panel = new Panel();
				int num = 32;
				Font font = base.Font;
				if (base.Control.ZoomFactor != 1f)
				{
					font = new Font(base.Font.FontFamily, base.Font.Size * base.Control.ZoomFactor, base.Font.Style);
				}
				using (Graphics graphics = base.Control.CreateGraphics())
				{
					num = (int)graphics.MeasureString(ST_BUTTONTEXT, font).Width + ((base.Control.ZoomFactor < 1f) ? ((int)(10f * base.Control.ZoomFactor)) : 10);
				}
				if (flag)
				{
					_panel.Bounds = new Rectangle(rectangle.X, rectangle.Y, rectangle.Width + num + (int)(6f * base.Control.ZoomFactor), rectangle.Height + 1);
				}
				else
				{
					_panel.Bounds = new Rectangle(rectangle.X, rectangle.Y, rectangle.Width, rectangle.Height + 1);
				}
				_panel.GotFocus += OnPanelGotFocus;
				_button = null;
				if (flag)
				{
					_button = new Button();
					_button.FlatStyle = FlatStyle.Standard;
					_button.Text = ST_BUTTONTEXT;
					_button.Size = new Size(num, _panel.Bounds.Height);
					_button.Location = new Point(_panel.Bounds.Width - _button.Size.Width, 0);
					_button.Font = font;
					_button.Click += OnButtonClick;
				}
				if (_bMultiLine)
				{
					_textEditor = new TextBox();
					_textEditor.BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
					_textEditor.Font = font;
					_textEditor.ForeColor = base.ForeColor;
					_textEditor.Multiline = true;
					_textEditor.BorderStyle = BorderStyle.None;
					_textEditor.Dock = DockStyle.Fill;
					if (base.Text == null)
					{
						_textEditor.Text = "";
					}
					else
					{
						_textEditor.Text = base.Text;
					}
					_control = _textEditor;
					_textEditor.SelectAll();
					_textEditor.KeyDown += OnInlineTextBoxKeyDown;
					_control.TextChanged += OnTextChanged;
				}
				else
				{
					_editor = APEnvironment.CreateSingleLineIECTextEditor();
					Debug.Assert(_editor != null);
					if (_editor is ISingleLineIECTextEditor4)
					{
						NWLArgumentFormatter nWLArgumentFormatter = new NWLArgumentFormatter();
						((ISingleLineIECTextEditor4)_editor).SetInputAssistantArgumentsFormatters((IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter);
					}
					if (_editor is ISingleLineIECTextEditor8)
					{
						((ISingleLineIECTextEditor8)_editor).ConsiderIntelliSenseOptions = true;
					}
					if (_context != null && _context.bInputAssistant)
					{
						((ISingleLineIECTextEditor)_editor).InputAssistantCategories = _context.InputAssistantCategories;
					}
					if (flag)
					{
						((ISingleLineIECTextEditor)_editor).Bounds = new Rectangle(0, 0, _panel.Bounds.Width - _button.Bounds.Width, _panel.Bounds.Height);
					}
					else
					{
						((ISingleLineIECTextEditor)_editor).Bounds = new Rectangle(0, 0, _panel.Bounds.Width, _panel.Bounds.Height);
					}
					((ISingleLineIECTextEditor)_editor).BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
					((ISingleLineIECTextEditor)_editor).Font = font;
					((ISingleLineIECTextEditor)_editor).ForeColor = base.ForeColor;
					if (base.Text == null)
					{
						((ISingleLineIECTextEditor)_editor).Text = "";
					}
					else
					{
						((ISingleLineIECTextEditor)_editor).Text = base.Text;
					}
					if (_context != null && _context.bInputAssistant)
					{
						((ISingleLineIECTextEditor)_editor).SetIntelliSenseItemsCallback(new IntelliSenseItemsCallback(EditorIntelliSenseItemsCallback));
					}
					((ISingleLineIECTextEditor)_editor).SetUserInputCallback(new UserInputCallback(EditorUserInputCallback));
					_control = ((ISingleLineIECTextEditor)_editor).Control;
					((ISingleLineIECTextEditor)_editor).SelectAll();
					_editor.KeyDown += OnInlineTextBoxKeyDown;
					_editor.KeyUp += OnKeyUp;
				}
				_panel.Tag = _control;
				base.Control.Controls.Add(_panel);
				_panel.Controls.Add(_control);
				if (_button != null)
				{
					_button.Tag = _editor;
					_panel.Controls.Add(_button);
				}
				base.Control.FocusChanged += OnControlFocusChanged;
				_control.Select();
				if (!_control.Focus())
				{
					Timer timer = new Timer();
					timer.Interval = 20;
					timer.Tick += OnUpdateFocus;
					timer.Enabled = true;
				}
				return true;
			}
		}
		return false;
	}

	private void OnUpdateFocus(object sender, EventArgs e)
	{
		if (_control != null)
		{
			_control.Focus();
		}
		(sender as Timer).Tick -= OnUpdateFocus;
	}

	private void OnKeyUp(object sender, KeyEventArgs e)
	{
		ResizeEditControl();
	}

	private void OnTextChanged(object sender, EventArgs e)
	{
		ResizeEditControl();
	}

	public bool BeginEdit(char cInitial)
	{
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(InlineEditor != null || _textEditor != null);
				if (InlineEditor != null)
				{
					InlineEditor.Text = new string(cInitial, 1);
					InlineEditor.Select(1, 0);
				}
				else
				{
					_textEditor.Text = new string(cInitial, 1);
					_textEditor.Select(1, 0);
				}
				return true;
			}
			return false;
		}
		catch
		{
			return false;
		}
	}

	public virtual bool BeginEdit(int nSelectionStart, int nSelectionLength)
	{
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(InlineEditor != null || _textEditor != null);
				if (InlineEditor != null)
				{
					InlineEditor.Select(nSelectionStart, nSelectionLength);
				}
				else
				{
					_textEditor.Select(nSelectionStart, nSelectionLength);
				}
				return true;
			}
			return false;
		}
		catch
		{
			return false;
		}
	}

	public virtual bool EndEdit(bool bCancel)
	{
		string text = null;
		if (_panel != null && base.Control != null)
		{
			base.Control.SuspendLayout();
			base.Control.AutoScroll = false;
			if (!_bMultiLine && _editor != null)
			{
				text = InlineEditor.Text;
				_editor.KeyDown -= OnInlineTextBoxKeyDown;
				_editor.KeyUp -= OnKeyUp;
			}
			else if (_bMultiLine && _textEditor != null)
			{
				text = _textEditor.Text;
				_textEditor.KeyDown -= OnInlineTextBoxKeyDown;
				_textEditor.TextChanged -= OnTextChanged;
			}
			GfxEdControl control = base.Control;
			Debug.Assert(control != null);
			control.FocusChanged -= OnControlFocusChanged;
			control.Controls.Remove(_panel);
			_panel = null;
			control.Focus();
			if (_bMultiLine && _textEditor != null)
			{
				_textEditor.Multiline = false;
			}
			_control = null;
			if (_editor is IDisposable)
			{
				((IDisposable)_editor).Dispose();
			}
			_editor = null;
			_textEditor = null;
			if (!bCancel)
			{
				AfterEditCancelEventArgs afterEditCancelEventArgs = new AfterEditCancelEventArgs(text);
				OnAfterEdit(afterEditCancelEventArgs);
				if (afterEditCancelEventArgs.Cancel)
				{
					BeginEdit();
					IsInEditMode = false;
					return false;
				}
			}
			base.Control.AutoScroll = true;
			base.Control.ResumeLayout();
		}
		if (bCancel)
		{
			if (base.Control.Parent is NWLEditor)
			{
				NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
				if (nWLEditor.LastAutoName != string.Empty && _bAutoTextPrepared && !nWLEditor.MessageIndicationController.DuringUpdateLanguageModel)
				{
					base.Text = "???";
					nWLEditor.LastAutoName = string.Empty;
					_bAutoTextPrepared = false;
				}
			}
		}
		else if (text != null)
		{
			base.Text = text;
		}
		IsInEditMode = false;
		return true;
	}

	public void DoEdit(string stNewText)
	{
		if (BeginEdit())
		{
			Debug.Assert((!_bMultiLine && InlineEditor != null) || (_bMultiLine && _textEditor != null));
			if (InlineEditor != null)
			{
				InlineEditor.Text = stNewText;
			}
			else if (_textEditor != null)
			{
				_textEditor.Text = stNewText;
			}
			EndEdit(bCancel: false);
		}
	}

	private void OnControlFocusChanged(object sender, EventArgs e)
	{
		base.Control.FocusChanged -= OnControlFocusChanged;
		NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
		if (_bAutoTextPrepared && nWLEditor != null && !string.IsNullOrEmpty(nWLEditor.LastAutoName))
		{
			if (base.Control.FocusedCell == null)
			{
				EndEdit(nWLEditor.DuringDragAndDrop);
			}
		}
		else if (!base.Focused)
		{
			EndEdit(bCancel: false);
		}
	}

	private void ResizeEditControl()
	{
		if (_control == null)
		{
			return;
		}
		int num = 0;
		int num2 = 0;
		using (Graphics graphics = _control.CreateGraphics())
		{
			num = graphics.MeasureString(_control.Text, _control.Font).ToSize().Width;
			num2 = CountLines(_control.Text) * _iHeight + 1;
		}
		if (num > _control.Width)
		{
			_panel.Width += num - _control.Width;
			if (_button != null)
			{
				_button.Location = new Point(_button.Location.X + num - _control.Width, _button.Location.Y);
			}
			_control.Width = num;
		}
		if (_bMultiLine && num2 > _panel.Height)
		{
			_panel.Height = num2;
			_control.Height = num2;
		}
	}

	protected virtual void OnInlineTextBoxKeyDown(object sender, KeyEventArgs e)
	{
		Control parent = (sender as Control).Parent;
		NWLEditor nWLEditor = parent.Parent.Parent as NWLEditor;
		_ = parent.Parent;
		if (e.KeyCode == Keys.Escape)
		{
			EndEdit(bCancel: true);
		}
		if (e.KeyCode == Keys.Down)
		{
			if (!_bMultiLine || SelectionLength != 0 || _textEditor.Text.IndexOf("\r\n", SelectionStart) < 0)
			{
				if (nWLEditor.LastAutoName != string.Empty && _bAutoTextPrepared)
				{
					EndEdit(bCancel: true);
				}
				else
				{
					EndEdit(bCancel: false);
				}
				nWLEditor.MoveDown();
			}
		}
		else if (e.KeyCode == Keys.Up && (!_bMultiLine || SelectionLength != 0 || _textEditor.Text.IndexOf("\r\n", SelectionStart) == _textEditor.Text.IndexOf("\r\n")))
		{
			if (nWLEditor.LastAutoName != string.Empty && _bAutoTextPrepared)
			{
				EndEdit(bCancel: true);
			}
			else
			{
				EndEdit(bCancel: false);
			}
			nWLEditor.MoveUp();
		}
	}

	private void OnPanelGotFocus(object sender, EventArgs e)
	{
		if (_control != null)
		{
			_control.Focus();
		}
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		object tag = ((Control)sender).Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		if (val != null && base.Text != null)
		{
			IInputAssistantService obj = APEnvironment.CreateInputAssistantService();
			Debug.Assert(obj != null);
			NWLArgumentFormatter nWLArgumentFormatter = new NWLArgumentFormatter();
			string text = obj.Invoke(_context.InputAssistantCategories, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, (IInputAssistantArgumentsFormatter)(object)nWLArgumentFormatter, _context.ProjectHandle, _context.ObjectGuid, (IWin32Window)(Control)sender);
			if (text != null)
			{
				val.Text = text;
			}
			val.Control.Focus();
		}
	}

	private void EditorIntelliSenseItemsCallback(string stAccessPath, out Icon[] icons, out string[] texts, out string[] descriptions, out bool bIncludeKeywordsIfAppropriate)
	{
		icons = null;
		texts = null;
		descriptions = null;
		bIncludeKeywordsIfAppropriate = false;
		if (stAccessPath == null || stAccessPath.Trim().Length == 0 || stAccessPath == ".")
		{
			IInputAssistantCategory[] inputAssistantCategories = _context.InputAssistantCategories;
			IIntelliSenseBuilder obj = APEnvironment.CreateIntelliSenseBuilder();
			obj.Categories = inputAssistantCategories;
			IInputAssistantItem[] items = obj.GetItems("", _context.ProjectHandle, _context.ObjectGuid);
			int num = items.Length;
			icons = new Icon[num];
			texts = new string[num];
			descriptions = new string[num];
			for (int i = 0; i < num; i++)
			{
				IInputAssistantItem obj2 = items[i];
				IInputAssistantItem2 val = (IInputAssistantItem2)(object)((obj2 is IInputAssistantItem2) ? obj2 : null);
				icons[i] = ((IInputAssistantItem)val).Icon;
				texts[i] = ((IInputAssistantItem)val).Name;
				if (val.Comment != null)
				{
					descriptions[i] = val.Comment;
				}
				else
				{
					descriptions[i] = string.Empty;
				}
			}
			return;
		}
		bool flag = default(bool);
		IIdentifierInfo[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetPrecompileContext(Guid.Empty).FindSubelements(_context.ObjectGuid, stAccessPath, (FindSubelementsFlags)8, ref flag);
		if (array == null)
		{
			return;
		}
		ICompiledType2 val2 = null;
		if (_context is BoxInstanceTextCellContext)
		{
			ICompiledType filteredBoxType = (_context as BoxInstanceTextCellContext).FilteredBoxType;
			val2 = (ICompiledType2)(object)((filteredBoxType is ICompiledType2) ? filteredBoxType : null);
		}
		List<Icon> list = new List<Icon>();
		List<string> list2 = new List<string>();
		List<string> list3 = new List<string>();
		for (int j = 0; j < array.Length; j++)
		{
			if (val2 == null || array[j].Type == null || ((ICompiledType)val2).IsEqual((ICompiledType)/*isinst with value type is only supported in some contexts*/))
			{
				list.Add(Common.GetIcon(array[j]));
				list2.Add(array[j].Name);
				if (array[j].Comment != null)
				{
					list3.Add(array[j].Comment);
				}
				else
				{
					list3.Add(string.Empty);
				}
			}
		}
		icons = new Icon[list.Count];
		texts = new string[list2.Count];
		descriptions = new string[list3.Count];
		list.CopyTo(icons);
		list2.CopyTo(texts);
		list3.CopyTo(descriptions);
	}

	private bool EditorUserInputCallback(char c)
	{
		switch (c)
		{
		case '\n':
			EndEdit(bCancel: false);
			if (base.Control.Parent is NWLEditor)
			{
				NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
				if (nWLEditor.LastAutoName == base.Text)
				{
					AutoTextPrepared = false;
					nWLEditor.DeclareAutoname();
				}
			}
			return true;
		case '\u001b':
			EndEdit(bCancel: true);
			return true;
		default:
			return false;
		}
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop == null)
		{
			return Pos.None;
		}
		bool num = AcceptDropAt(objectToDrop, Pos.Inside);
		Rectangle r;
		bool flag = Contains(Pos.Inside, p, out r);
		if (num && flag)
		{
			return Pos.Inside;
		}
		return Pos.None;
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Invalid comparison between Unknown and I4
		//IL_0092: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Invalid comparison between Unknown and I4
		if (o != null)
		{
			NWLEditor nWLEditor = base.Control.Parent as NWLEditor;
			if (o is string && base.Tag is long)
			{
				long positionType = NWLElementPosition.GetPositionType((long)base.Tag);
				string text = (o as string).Trim();
				if (string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, text, out var _)))
				{
					IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
					IToken val2 = default(IToken);
					if ((int)val.GetNext(ref val2) == 15)
					{
						return false;
					}
					if ((int)val.GetNext(ref val2) != 21)
					{
						return false;
					}
					if (pos == Pos.Inside && positionType != 17592186044416L && positionType != 35184372088832L && positionType != 123145302310912L)
					{
						return true;
					}
				}
				else if (pos == Pos.Inside && positionType != 17592186044416L && positionType != 35184372088832L && positionType != 123145302310912L)
				{
					return true;
				}
			}
		}
		return false;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		if (AcceptDropAt(dropObj, Pos.Inside))
		{
			Rectangle r;
			bool num = Contains(Pos.Inside, dropPoint, out r);
			if (num)
			{
				r.Inflate(1, 1);
			}
			Brush brush = Brushes.LightGray;
			if (num)
			{
				brush = Brushes.LightGreen;
			}
			e.Graphics.FillRectangle(brush, r);
			e.Graphics.DrawRectangle(Pens.Black, r);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		if (position == Pos.Inside)
		{
			r = base.AbsoluteBounds;
			return r.Contains(p);
		}
		r = default(Rectangle);
		return false;
	}

	public virtual bool CanBeginDrag(Point p)
	{
		if (base.Control.Parent is NWLEditor)
		{
			return true;
		}
		return false;
	}
}
