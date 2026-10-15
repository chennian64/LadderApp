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
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCSynEdTextCell : CFCTextCell, ICFCSynEdTextCell, ICFCTextCell, ICFCCell, IGfxCell
{
	private Panel _panel;

	private bool _bAutoTextPrepared;

	private int _nButtonSize;

	private static readonly StringFormat s_stringFormat;

	public override StringFormat StringFormat => s_stringFormat;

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
					return graphics.MeasureString(base.Text, base.Font, -1, s_stringFormat).ToSize();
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
			if (InlineEditor != null)
			{
				return InlineEditor.SelectionStart;
			}
			return 0;
		}
	}

	public override int SelectionLength
	{
		get
		{
			if (InlineEditor != null)
			{
				return InlineEditor.SelectionLength;
			}
			return base.Text.Length;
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
			object tag = _panel.Tag;
			return (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		}
	}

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

	public bool IsInstanceText
	{
		get
		{
			//IL_0036: Unknown result type (might be due to invalid IL or missing references)
			//IL_003c: Expected O, but got Unknown
			if (base.Parent != null && base.Parent is CFCCell)
			{
				ICFCText val = (ICFCText)base.Adapter.Host.ImplementationObject.Find(base.ItemId);
				ICFCItem obj = base.Adapter.Host.ImplementationObject.Find((base.Parent as CFCCell).ItemId);
				ICFCElement val2 = (ICFCElement)(object)((obj is ICFCElement) ? obj : null);
				if (val2 != null)
				{
					if (TypeGuidAttribute.FromObject((object)val2).Guid == APEnvironment.CFCBoxElementTypeGuid && val2.Texts[val2.Inputs.Count + val2.Outputs.Count + 1] == val)
					{
						return true;
					}
					return false;
				}
				return false;
			}
			return false;
		}
	}

	static CFCSynEdTextCell()
	{
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Near;
		s_stringFormat.FormatFlags = StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
		s_stringFormat.HotkeyPrefix = HotkeyPrefix.None;
		s_stringFormat.LineAlignment = StringAlignment.Center;
		s_stringFormat.Trimming = StringTrimming.None;
	}

	public CFCSynEdTextCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId)
	{
		ICFCItem obj = adapter.Host.ImplementationObject.Find(nItemId);
		ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
		Debug.Assert(val != null);
		base.Text = val.Text;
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
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0063: Invalid comparison between Unknown and I4
		//IL_0090: Unknown result type (might be due to invalid IL or missing references)
		//IL_0096: Invalid comparison between Unknown and I4
		base.OnPaintCellLayer(e);
		GfxCell gfxCell = this;
		while (gfxCell != null && gfxCell.Parent != null)
		{
			gfxCell = gfxCell.Parent;
		}
		if (gfxCell != null && gfxCell is CFCCell)
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find((base.Parent as CFCCell).ItemId);
			ICFCElement2 val = (ICFCElement2)(object)((obj is ICFCElement2) ? obj : null);
			if (val != null)
			{
				if ((int)val.PageArea == 3 && base.Adapter.GetMarginRect(val, (PageArea)1).Contains(base.AbsoluteBounds))
				{
					s_stringFormat.Trimming = StringTrimming.EllipsisCharacter;
				}
				else if ((int)val.PageArea == 4 && base.Adapter.GetMarginRect(val, (PageArea)2).Contains(base.AbsoluteBounds))
				{
					s_stringFormat.Trimming = StringTrimming.EllipsisCharacter;
				}
				else
				{
					s_stringFormat.Trimming = StringTrimming.None;
				}
			}
		}
		Color color = (base.Selected ? base.SelectedBackColor : Color.Transparent);
		if (base.Adapter.ForcedValueCache.Values.Contains(base.ItemId))
		{
			color = Color.FromArgb(0, 204, 0);
		}
		using (Brush brush = new SolidBrush(color))
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.X++;
			absoluteBounds.Y++;
			absoluteBounds.Width -= 2;
			absoluteBounds.Height -= 2;
			e.Graphics.FillRectangle(brush, absoluteBounds);
		}
		using Brush brush2 = new SolidBrush(base.Selected ? base.SelectedDarkBackColor : base.ForeColor);
		e.Graphics.DrawString(base.Text, base.Font, brush2, base.AbsoluteBounds, s_stringFormat);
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
		//IL_002d: Expected O, but got Unknown
		//IL_0365: Unknown result type (might be due to invalid IL or missing references)
		//IL_036f: Expected O, but got Unknown
		//IL_0352: Unknown result type (might be due to invalid IL or missing references)
		//IL_035c: Expected O, but got Unknown
		if (!EndEdit(bCancel: false, bByKeyboard: false))
		{
			return false;
		}
		ICFCText val = (ICFCText)base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		if (val.Modifiable)
		{
			CancelEventArgs cancelEventArgs = new CancelEventArgs();
			OnBeforeEdit(cancelEventArgs);
			if (cancelEventArgs.Cancel)
			{
				return false;
			}
			if (base.Control != null)
			{
				_nButtonSize = 24;
				using (Graphics graphics = base.Control.CreateGraphics())
				{
					_nButtonSize = graphics.MeasureString("...", base.Font).ToSize().Width + ((base.Control.ZoomFactor < 1f) ? ((int)((float)base.Adapter.GridSize * base.Control.ZoomFactor)) : base.Adapter.GridSize);
				}
				Rectangle rectangle = base.Control.RectangleToControl(base.AbsoluteBounds);
				Font font = base.Font;
				if (base.Control.ZoomFactor != 1f)
				{
					_nButtonSize = (int)((float)_nButtonSize * base.Control.ZoomFactor);
					font = new Font(font.FontFamily, font.Size * base.Control.ZoomFactor, font.Style);
				}
				_panel = new Panel();
				_panel.Bounds = new Rectangle(rectangle.X, rectangle.Y, rectangle.Width + _nButtonSize + (int)(6f * base.Control.ZoomFactor), rectangle.Height + 1 + 5);
				_panel.GotFocus += OnPanelGotFocus;
				IInputAssistantCategory[] array = null;
				array = ((ICFCItem)val).InputAssistantCategories;
				Button button = new Button();
				button.FlatStyle = FlatStyle.Standard;
				button.Text = "...";
				button.Size = new Size(_nButtonSize, _panel.Bounds.Height);
				button.Location = new Point(_panel.Bounds.Width - button.Size.Width - (int)(6f * base.Control.ZoomFactor), 0);
				button.Font = font;
				button.Click += OnButtonClick;
				button.Dock = DockStyle.Right;
				button.Visible = array != null && array.Length != 0;
				ISingleLineIECTextEditor8 val2 = APEnvironment.CreateSingleLineIECTextEditor();
				Debug.Assert(val2 != null);
				val2.ConsiderIntelliSenseOptions = true;
				((ISingleLineIECTextEditor5)val2).InputAssistantGuid = base.Adapter.Host.ObjectGuid;
				((ISingleLineIECTextEditor)val2).InputAssistantCategories = array;
				((ISingleLineIECTextEditor)val2).BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
				((ISingleLineIECTextEditor)val2).Bounds = new Rectangle(0, 0, _panel.Bounds.Width - button.Bounds.Width, _panel.Bounds.Height);
				((ISingleLineIECTextEditor)val2).Font = font;
				((ISingleLineIECTextEditor)val2).ForeColor = base.ForeColor;
				((ISingleLineIECTextEditor)val2).Text = val.Text;
				if (array != null)
				{
					((ISingleLineIECTextEditor)val2).SetIntelliSenseItemsCallback(new IntelliSenseItemsCallback(EditorIntelliSenseItemsCallback));
				}
				((ISingleLineIECTextEditor)val2).SetUserInputCallback(new UserInputCallback(EditorUserInputCallback));
				if (val2 != null)
				{
					((ISingleLineIECTextEditor3)val2).TextChanged += EditorTextChanged;
				}
				if (val2 != null)
				{
					((ISingleLineIECTextEditor4)val2).SetInputAssistantArgumentsFormatters(EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON);
				}
				if (!_bAutoTextPrepared)
				{
					((ISingleLineIECTextEditor)val2).SelectAll();
				}
				((ISingleLineIECTextEditor)val2).Control.Dock = DockStyle.Fill;
				_panel.Tag = val2;
				button.Tag = val2;
				_panel.Controls.Add(((ISingleLineIECTextEditor)val2).Control);
				_panel.Controls.Add(button);
				base.Control.Controls.Add(_panel);
				AdaptPanelBounds();
				((ISingleLineIECTextEditor)val2).Control.Focus();
				base.Control.FocusChanged += OnControlFocusChanged;
				return true;
			}
		}
		return false;
	}

	public override bool BeginEdit(char cInitial)
	{
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(InlineEditor != null);
				InlineEditor.Text = new string(cInitial, 1);
				InlineEditor.Select(1, 0);
				if (InlineEditor is ISingleLineIECTextEditor8)
				{
					((ISingleLineIECTextEditor8)InlineEditor).InvokeAfterUserInput(cInitial);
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

	public override bool BeginEdit(int nSelectionStart, int nSelectionLength)
	{
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(InlineEditor != null);
				InlineEditor.Select(nSelectionStart, nSelectionLength);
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
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0103: Unknown result type (might be due to invalid IL or missing references)
		//IL_0109: Expected O, but got Unknown
		string text = null;
		if (_panel != null && base.Control != null)
		{
			bool containsFocus = _panel.ContainsFocus;
			GfxEdControl control = base.Control;
			Debug.Assert(control != null);
			control.FocusChanged -= OnControlFocusChanged;
			control.Controls.Remove(_panel);
			if (containsFocus)
			{
				control.Focus();
			}
			text = InlineEditor.Text;
			if (InlineEditor is ISingleLineIECTextEditor3)
			{
				((ISingleLineIECTextEditor3)InlineEditor).TextChanged -= EditorTextChanged;
			}
			if (_panel.Tag is IDisposable)
			{
				((IDisposable)_panel.Tag).Dispose();
			}
			_panel = null;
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
		if (bCancel)
		{
			if (base.Control.Parent is CFCEditor)
			{
				CFCEditor cFCEditor = base.Control.Parent as CFCEditor;
				if (cFCEditor.LastAutoName != string.Empty && _bAutoTextPrepared)
				{
					base.Text = "???";
					cFCEditor.LastAutoName = string.Empty;
					_bAutoTextPrepared = false;
				}
			}
		}
		else if (text != null)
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
			Debug.Assert(InlineEditor != null);
			InlineEditor.Text = stNewText;
			EndEdit(bCancel: false, bByKeyboard: false);
		}
	}

	private void OnControlFocusChanged(object sender, EventArgs e)
	{
		CFCEditor cFCEditor = base.Control.Parent as CFCEditor;
		if (_bAutoTextPrepared && cFCEditor != null && !string.IsNullOrEmpty(cFCEditor.LastAutoName))
		{
			EndEdit(bCancel: true, bByKeyboard: false);
		}
		else if (!base.Focused)
		{
			EndEdit(bCancel: false, bByKeyboard: false);
		}
	}

	private void OnInlineTextBoxKeyDown(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Return)
		{
			EndEdit(bCancel: false, bByKeyboard: true);
		}
		else if (e.KeyCode == Keys.Escape)
		{
			EndEdit(bCancel: true, bByKeyboard: true);
		}
	}

	private void OnPanelGotFocus(object sender, EventArgs e)
	{
		if (InlineEditor != null)
		{
			InlineEditor.Control.Focus();
		}
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Expected O, but got Unknown
		object tag = ((Control)sender).Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		ICFCText val2 = (ICFCText)base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		if (val != null && val2 != null)
		{
			IInputAssistantService obj = APEnvironment.CreateInputAssistantService();
			Debug.Assert(obj != null);
			IInputAssistantCategory[] array = ((ICFCItem)val2).InputAssistantCategories;
			if (array == null)
			{
				array = (IInputAssistantCategory[])(object)new IInputAssistantCategory[0];
			}
			string text = obj.Invoke(array, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, EmptyInputAssistantArgumentsFormatter.SINGLETON, base.Adapter.Host.ProjectHandle, base.Adapter.Host.ObjectGuid, (IWin32Window)(Control)sender);
			if (text != null)
			{
				val.Text = text;
				val.SelectAll();
			}
			val.Control.Focus();
		}
	}

	private void EditorIntelliSenseItemsCallback(string stAccessPath, out Icon[] icons, out string[] texts, out string[] descriptions, out bool bIncludeKeywordsIfAppropriate)
	{
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Expected O, but got Unknown
		icons = null;
		texts = null;
		descriptions = null;
		bIncludeKeywordsIfAppropriate = false;
		if (stAccessPath == null || stAccessPath.Trim().Length == 0 || stAccessPath == ".")
		{
			ICFCText val = (ICFCText)base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			IInputAssistantCategory[] categories = ((val != null) ? ((ICFCItem)val).InputAssistantCategories : null);
			IIntelliSenseBuilder obj = APEnvironment.CreateIntelliSenseBuilder();
			obj.Categories = categories;
			LList<IInputAssistantItem> lList = new LList<IInputAssistantItem>(obj.GetItems("", base.Adapter.Host.ProjectHandle, base.Adapter.Host.ObjectGuid));
			lList.RemoveAll((IInputAssistantItem p) => p.Name == "AND_THEN" || p.Name == "OR_ELSE");
			int count = lList.Count;
			icons = new Icon[count];
			texts = new string[count];
			descriptions = new string[count];
			for (int i = 0; i < count; i++)
			{
				IInputAssistantItem obj2 = lList[i];
				IInputAssistantItem2 val2 = (IInputAssistantItem2)(object)((obj2 is IInputAssistantItem2) ? obj2 : null);
				icons[i] = ((IInputAssistantItem)val2).Icon;
				texts[i] = ((IInputAssistantItem)val2).Name;
				if (val2.Comment != null)
				{
					descriptions[i] = val2.Comment;
				}
				else
				{
					descriptions[i] = string.Empty;
				}
			}
			return;
		}
		bool flag = default(bool);
		IIdentifierInfo[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetPrecompileContext(Guid.Empty).FindSubelements(base.Adapter.Host.ObjectGuid, stAccessPath, (FindSubelementsFlags)8, ref flag);
		if (array == null)
		{
			return;
		}
		icons = new Icon[array.Length];
		texts = new string[array.Length];
		descriptions = new string[array.Length];
		for (int j = 0; j < array.Length; j++)
		{
			icons[j] = Common.GetIcon(array[j]);
			texts[j] = array[j].Name;
			if (array[j].Comment != null)
			{
				descriptions[j] = array[j].Comment;
			}
			else
			{
				descriptions[j] = string.Empty;
			}
		}
	}

	private bool EditorUserInputCallback(char c)
	{
		switch (c)
		{
		case '\n':
			EndEdit(bCancel: false, bByKeyboard: true);
			if (AutoTextPrepared)
			{
				base.Adapter.OnTextCellTextChanged(this, new GfxCellTextChangedEventArgs(this, base.Text, base.Text));
			}
			return true;
		case '\u001b':
			EndEdit(bCancel: true, bByKeyboard: true);
			return true;
		default:
			return false;
		}
	}

	private void EditorTextChanged(object sender, EventArgs e)
	{
		AdaptPanelBounds();
		_measuredDisplayStringRect = Rectangle.Empty;
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		return (base.Parent as CFCBasicElementCell).GetNeighborCellOfTextCell(this, direction);
	}

	private void AdaptPanelBounds()
	{
		if (InlineEditor == null)
		{
			return;
		}
		using Graphics graphics = InlineEditor.Control.CreateGraphics();
		Size size = graphics.MeasureString(string.IsNullOrEmpty(InlineEditor.Text) ? "I" : InlineEditor.Text, InlineEditor.Font).ToSize();
		size.Width = Math.Max(size.Width + _nButtonSize + (int)(6f * base.Control.ZoomFactor), 24) + (string.IsNullOrEmpty(InlineEditor.Text) ? 24 : 10);
		size.Height += 5;
		Point location = base.Control.PointToControl(base.AbsoluteLocation);
		Rectangle rectangle = base.Control.RectangleToControl(base.AbsoluteBounds);
		if (base.Parent is CFCSourceConnectionMarkCell || base.Parent is CFCSinkConnectionMarkCell)
		{
			size.Width = Math.Max(size.Width, graphics.MeasureString(Strings.PressCtrlEnterForANewLine, InlineEditor.Font).ToSize().Width) + 32;
		}
		else if (rectangle.Width > size.Width)
		{
			location.X = rectangle.Left + (rectangle.Width / 2 - size.Width / 2);
		}
		_panel.Bounds = new Rectangle(location, size);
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
