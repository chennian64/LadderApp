#define DEBUG
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Text;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public abstract class SFCTextCell : SFCCell
{
	private Panel _panel;

	private bool _bEditable = true;

	private bool _bReadOnly;

	private bool _bFixedSize = true;

	protected StringAlignment _alignment = StringAlignment.Center;

	protected StringAlignment _lineAlignment = StringAlignment.Center;

	protected StringFormat _format;

	public bool Editable
	{
		get
		{
			return _bEditable;
		}
		set
		{
			_bEditable = value;
		}
	}

	public bool ReadOnly
	{
		get
		{
			return _bReadOnly;
		}
		set
		{
			_bReadOnly = value;
		}
	}

	public bool FixedSize
	{
		get
		{
			return _bFixedSize;
		}
		set
		{
			_bFixedSize = value;
		}
	}

	public StringAlignment Alignment
	{
		get
		{
			return _alignment;
		}
		set
		{
			_alignment = value;
			_format = null;
			InitFormat();
		}
	}

	public StringAlignment LineAlignment
	{
		get
		{
			return _lineAlignment;
		}
		set
		{
			_lineAlignment = value;
			_format = null;
			InitFormat();
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public override Size PreferredSize
	{
		get
		{
			GfxEdControl control = base.Control;
			if (control != null)
			{
				InitFormat();
				using Graphics graphics = control.CreateGraphics();
				if (base.Adapter.PrintMode)
				{
					graphics.PageUnit = GraphicsUnit.Millimeter;
					graphics.PageScale = 0.1f;
				}
				Size result = graphics.MeasureString(FullText, base.Font, -1).ToSize();
				result.Width += 5;
				return result;
			}
			return base.Size;
		}
	}

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public int SelectionStart
	{
		get
		{
			if (InlineEditor != null)
			{
				if (InlineEditor.SelectionStart >= 0)
				{
					return InlineEditor.SelectionStart;
				}
				return InlineEditor.Text.Length;
			}
			return 0;
		}
	}

	public int SelectionLength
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

	public virtual string FullText => base.Text;

	public event CancelEventHandler BeforeEdit;

	public event AfterEditCancelEventHandler AfterEdit;

	public SFCTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	protected void InitFormat()
	{
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.HotkeyPrefix = HotkeyPrefix.None;
			_format.LineAlignment = _lineAlignment;
			_format.Trimming = StringTrimming.EllipsisCharacter;
			_format.FormatFlags |= StringFormatFlags.NoWrap;
		}
	}

	public int GetPreferredHeight(int nWidth)
	{
		GfxEdControl control = base.Control;
		if (control != null)
		{
			InitFormat();
			using Graphics graphics = control.CreateGraphics();
			if (base.Adapter.PrintMode)
			{
				graphics.PageUnit = GraphicsUnit.Millimeter;
				graphics.PageScale = 0.1f;
			}
			return graphics.MeasureString(FullText, base.Font, nWidth, _format).ToSize().Height;
		}
		return base.Adapter.GridSize;
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	public abstract override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative);

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		InitFormat();
		string fullText = FullText;
		Brush brush = null;
		if (base.Selected)
		{
			using (brush = new SolidBrush(SelectionFaceColor))
			{
				e.Graphics.FillRectangle(brush, base.AbsoluteBounds);
			}
		}
		using (brush = new SolidBrush(base.Selected ? base.SelectedDarkBackColor : (OnlineActive ? SFCGfxAdapter.FaceColor : base.ForeColor)))
		{
			e.Graphics.DrawString(fullText, base.Font, brush, base.AbsoluteBounds, _format);
		}
		DrawMessageIndication(e.Graphics);
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Width--;
			absoluteBounds.Height--;
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds);
		}
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		if (base.Selected)
		{
			BeginEdit();
		}
	}

	protected virtual void OnBeforeEdit(CancelEventArgs e)
	{
		if (this.BeforeEdit != null)
		{
			this.BeforeEdit(this, e);
		}
	}

	protected virtual void OnAfterEdit(AfterEditCancelEventArgs e)
	{
		if (this.AfterEdit != null)
		{
			this.AfterEdit(this, e);
		}
	}

	public bool BeginEdit()
	{
		//IL_02f4: Unknown result type (might be due to invalid IL or missing references)
		//IL_02fe: Expected O, but got Unknown
		//IL_0307: Unknown result type (might be due to invalid IL or missing references)
		//IL_0311: Expected O, but got Unknown
		//IL_0323: Unknown result type (might be due to invalid IL or missing references)
		//IL_033e: Unknown result type (might be due to invalid IL or missing references)
		if (!EndEdit(bCancel: false))
		{
			return false;
		}
		if (Editable)
		{
			ISFCItem item = base.Item;
			if (item == null)
			{
				return false;
			}
			CancelEventArgs cancelEventArgs = new CancelEventArgs();
			OnBeforeEdit(cancelEventArgs);
			if (cancelEventArgs.Cancel)
			{
				return false;
			}
			if (base.Control != null)
			{
				if (base.Adapter.Implementation.GetElement(item) is ISFCJump)
				{
					APEnvironment.Engine.Frame.EditorViewInFront.Editor.Save(true);
				}
				IInputAssistantCategory[] array = null;
				if (!ReadOnly)
				{
					array = base.InputAssistantCategories;
				}
				bool flag = array != null && array.Length != 0;
				int num = 0;
				if (flag)
				{
					num = 24;
				}
				Rectangle rectangle = base.Control.RectangleToControl(base.AbsoluteBounds);
				_panel = new Panel();
				_panel.Bounds = new Rectangle(rectangle.X, rectangle.Y, rectangle.Width + num, rectangle.Height + 1);
				_panel.GotFocus += OnPanelGotFocus;
				Font font = base.Font;
				if (base.Control.ZoomFactor != 1f)
				{
					font = new Font(base.Font.FontFamily, base.Font.Size * base.Control.ZoomFactor, base.Font.Style);
				}
				using (Graphics graphics = base.Control.CreateGraphics())
				{
					num = (int)graphics.MeasureString("...", font).Width + ((base.Control.ZoomFactor < 1f) ? ((int)(10f * base.Control.ZoomFactor)) : 10);
				}
				Button button = new Button();
				button.FlatStyle = FlatStyle.Standard;
				button.Text = "...";
				button.Size = new Size(num, _panel.Bounds.Height);
				button.Location = new Point(_panel.Bounds.Width - button.Size.Width, 0);
				button.Font = font;
				button.Click += OnButtonClick;
				button.Visible = flag;
				ISingleLineIECTextEditor val = APEnvironment.CreateSingleLineIECTextEditor();
				Debug.Assert(val != null);
				val.InputAssistantCategories = array;
				val.BackColor = ((base.BackColor == Color.Transparent) ? Color.White : base.BackColor);
				val.Bounds = new Rectangle(0, 0, _panel.Bounds.Width - button.Bounds.Width, _panel.Bounds.Height);
				val.Font = font;
				val.ForeColor = base.ForeColor;
				val.Text = base.Text;
				val.SetIntelliSenseItemsCallback(new IntelliSenseItemsCallback(EditorIntelliSenseItemsCallback));
				val.SetUserInputCallback(new UserInputCallback(EditorUserInputCallback));
				val.SelectAll();
				if (val is ISingleLineIECTextEditor2)
				{
					((ISingleLineIECTextEditor2)val).ReadOnly = ReadOnly;
				}
				if (val is ISingleLineIECTextEditor8)
				{
					((ISingleLineIECTextEditor8)val).ConsiderIntelliSenseOptions = true;
				}
				_panel.Tag = val;
				button.Tag = val;
				_panel.Controls.Add(val.Control);
				_panel.Controls.Add(button);
				base.Control.Controls.Add(_panel);
				val.Control.Focus();
				base.Control.FocusChanged += OnControlSelectionChanged;
				return true;
			}
		}
		return false;
	}

	public bool BeginEdit(char cInitial)
	{
		try
		{
			if (BeginEdit())
			{
				Debug.Assert(InlineEditor != null);
				InlineEditor.Text = new string(cInitial, 1);
				InlineEditor.Select(1, 0);
				return true;
			}
			return false;
		}
		catch
		{
			return false;
		}
	}

	public bool BeginEdit(int nSelectionStart, int nSelectionLength)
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

	public bool EndEdit(bool bCancel)
	{
		string text = null;
		if (_panel != null && base.Control != null)
		{
			GfxEdControl control = base.Control;
			Debug.Assert(control != null);
			control.FocusChanged -= OnControlSelectionChanged;
			control.Controls.Remove(_panel);
			control.Focus();
			if (InlineEditor != null)
			{
				text = InlineEditor.Text;
			}
			if (_panel.Tag is IDisposable)
			{
				((IDisposable)_panel.Tag).Dispose();
			}
			_panel = null;
			if (!bCancel)
			{
				AfterEditCancelEventArgs afterEditCancelEventArgs = new AfterEditCancelEventArgs(text);
				OnAfterEdit(afterEditCancelEventArgs);
				if (afterEditCancelEventArgs.Cancel)
				{
					BeginEdit();
					return false;
				}
			}
		}
		if (text != null && !bCancel)
		{
			base.Text = text;
		}
		return true;
	}

	public void DoEdit(string stNewText)
	{
		if (BeginEdit())
		{
			Debug.Assert(InlineEditor != null);
			InlineEditor.Text = stNewText;
			EndEdit(bCancel: false);
		}
	}

	private void OnControlSelectionChanged(object sender, EventArgs e)
	{
		if (!base.Focused)
		{
			EndEdit(bCancel: false);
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

	private void OnPanelGotFocus(object sender, EventArgs e)
	{
		if (InlineEditor != null)
		{
			InlineEditor.Control.Focus();
		}
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		object tag = ((Control)sender).Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		_ = base.Adapter.Implementation;
		if (val != null)
		{
			IInputAssistantService obj = APEnvironment.CreateInputAssistantService();
			Debug.Assert(obj != null);
			IInputAssistantCategory[] array = base.InputAssistantCategories;
			if (array == null)
			{
				array = (IInputAssistantCategory[])(object)new IInputAssistantCategory[0];
			}
			string text = obj.Invoke(array, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, base.Adapter.ProjectHandle, base.Adapter.ObjectGuid, (IWin32Window)(Control)sender);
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
			LDictionary<string, IInputAssistantItem> lDictionary = new LDictionary<string, IInputAssistantItem>();
			IInputAssistantCategory[] inputAssistantCategories = base.InputAssistantCategories;
			if (inputAssistantCategories == null)
			{
				return;
			}
			IIntelliSenseBuilder obj = APEnvironment.CreateIntelliSenseBuilder();
			obj.Categories = inputAssistantCategories;
			IInputAssistantItem[] items = obj.GetItems("", base.Adapter.ProjectHandle, base.Adapter.ObjectGuid);
			foreach (IInputAssistantItem val in items)
			{
				if (val.Selectable)
				{
					string name = val.Name;
					lDictionary[name] = val;
				}
			}
			int count = lDictionary.Count;
			int num = 0;
			icons = new Icon[count];
			texts = new string[count];
			descriptions = new string[count];
			{
				foreach (KeyValuePair<string, IInputAssistantItem> item in lDictionary)
				{
					icons[num] = item.Value.Icon;
					texts[num] = item.Key;
					descriptions[num] = string.Empty;
					num++;
				}
				return;
			}
		}
		bool flag = default(bool);
		IIdentifierInfo[] array = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetPrecompileContext(Guid.Empty).FindSubelements(base.Adapter.ObjectGuid, stAccessPath, (FindSubelementsFlags)0, ref flag);
		if (array != null)
		{
			icons = new Icon[array.Length];
			texts = new string[array.Length];
			descriptions = new string[array.Length];
			for (int j = 0; j < array.Length; j++)
			{
				icons[j] = Common.GetIcon(array[j]);
				texts[j] = array[j].Name;
				descriptions[j] = string.Empty;
			}
		}
	}

	private bool EditorUserInputCallback(char c)
	{
		switch (c)
		{
		case '\n':
			EndEdit(bCancel: false);
			return true;
		case '\u001b':
			EndEdit(bCancel: true);
			return true;
		default:
			return false;
		}
	}

	private void DrawMessageIndication(Graphics g)
	{
		SFCEditor sFCEditor = null;
		if (base.Adapter.Control.Parent is SFCEditor)
		{
			sFCEditor = (SFCEditor)base.Adapter.Control.Parent;
		}
		if (sFCEditor == null && base.Adapter.Control.Parent != null && base.Adapter.Control.Parent.Parent is SFCEditor)
		{
			sFCEditor = (SFCEditor)base.Adapter.Control.Parent.Parent;
		}
		if (sFCEditor == null)
		{
			return;
		}
		IEnumerable<MessageIndication> messageIndications = sFCEditor.MessageIndicationController.GetMessageIndications((MessageIndication p) => p.ItemId == base.ItemId);
		if (!messageIndications.Any() && base.Parent is SFCCell)
		{
			messageIndications = sFCEditor.MessageIndicationController.GetMessageIndications((MessageIndication p) => p.ItemId == (base.Parent as SFCCell).ItemId);
		}
		if (messageIndications.Any())
		{
			MessageIndication messageIndication = messageIndications.FirstOrDefault((MessageIndication p) => p.Precompile && ((int)p.Severity == 2 || (int)p.Severity == 1));
			MessageIndication messageIndication2 = messageIndications.FirstOrDefault((MessageIndication p) => !p.Precompile && ((int)p.Severity == 2 || (int)p.Severity == 1));
			MessageIndication messageIndication3 = messageIndications.FirstOrDefault((MessageIndication p) => p.Precompile && (int)p.Severity == 4);
			MessageIndication messageIndication4 = messageIndications.FirstOrDefault((MessageIndication p) => !p.Precompile && (int)p.Severity == 4);
			Rectangle measuredDisplayStringRect = GetMeasuredDisplayStringRect(g);
			if (messageIndication != null)
			{
				DrawWavyMessageIndication(g, Pens.Red, measuredDisplayStringRect);
			}
			else if (messageIndication2 != null)
			{
				DrawLineMessageIndication(g, Pens.Red, measuredDisplayStringRect);
			}
			else if (messageIndication3 != null)
			{
				DrawWavyMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
			}
			else if (messageIndication4 != null)
			{
				DrawLineMessageIndication(g, Pens.Blue, measuredDisplayStringRect);
			}
		}
	}

	private void DrawLineMessageIndication(Graphics g, Pen pen, Rectangle rect)
	{
		g.DrawLine(pen, rect.Left, rect.Bottom - 2, rect.Right, rect.Bottom - 2);
		g.DrawLine(pen, rect.Left, rect.Bottom, rect.Right, rect.Bottom);
	}

	private void DrawWavyMessageIndication(Graphics g, Pen pen, Rectangle rect)
	{
		int num = rect.Bottom - 2;
		for (int i = rect.Left; i < rect.Right; i += 4)
		{
			g.DrawLine(pen, i, num, i + 1, num - 1);
			g.DrawLine(pen, i + 1, num - 1, i + 3, num + 1);
		}
	}

	internal Rectangle GetMeasuredDisplayStringRect(Graphics g)
	{
		Rectangle result = Rectangle.Empty;
		StringFormat stringFormat = _format.Clone() as StringFormat;
		IEnumerable<string> enumerable = ChunkUpTo(base.Text, 32);
		int num = 0;
		int num2 = 0;
		foreach (string item in enumerable)
		{
			List<CharacterRange> list = new List<CharacterRange>();
			for (int i = 0; i < item.Length; i++)
			{
				_ = num * 32 + i;
				_ = 0;
				list.Add(new CharacterRange(i, 1));
			}
			stringFormat.SetMeasurableCharacterRanges(list.ToArray());
			Region[] array = g.MeasureCharacterRanges(item, base.Font, base.AbsoluteBounds, stringFormat);
			for (int j = 0; j < array.Length; j++)
			{
				Rectangle rectangle = Rectangle.Round(array[j].GetBounds(g));
				if (result.IsEmpty)
				{
					result = rectangle;
					continue;
				}
				result.Width += rectangle.Width;
				num2 = rectangle.Width;
			}
			num++;
		}
		if (num > 3)
		{
			result.Width += 3 * num2;
		}
		if (result.IsEmpty)
		{
			return base.AbsoluteBounds;
		}
		return result;
	}

	private IEnumerable<string> ChunkUpTo(string str, int maxChunkSize)
	{
		for (int i = 0; i < str.Length; i += maxChunkSize)
		{
			yield return str.Substring(i, Math.Min(maxChunkSize, str.Length - i));
		}
	}
}
