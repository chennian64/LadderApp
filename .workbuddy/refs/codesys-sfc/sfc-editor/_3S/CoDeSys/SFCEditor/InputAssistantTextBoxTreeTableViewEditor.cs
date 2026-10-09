#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.PropertyView;

namespace _3S.CoDeSys.SFCEditor;

public class InputAssistantTextBoxTreeTableViewEditor : IPropertyViewEditor3, IPropertyViewEditor2, IPropertyViewEditor, IInputAssistantTarget
{
	private Guid _gdObject;

	private int _nProjectHandle;

	private IInputAssistantCategory[] _categories;

	private bool _bReadOnly;

	public IInputAssistantArgumentsFormatter FunctionBlockArgumentsFormatter => null;

	public IInputAssistantArgumentsFormatter ActionArgumentsFormatter => null;

	public IInputAssistantArgumentsFormatter ProgramArgumentsFormatter => null;

	public bool IsEnabled => true;

	public IInputAssistantArgumentsFormatter MethodArgumentsFormatter => null;

	public IInputAssistantArgumentsFormatter FunctionArgumentsFormatter => null;

	public InputAssistantTextBoxTreeTableViewEditor(IInputAssistantCategory[] categories, bool bReadOnly, int nProjectHandle, Guid objectGuid)
	{
		_nProjectHandle = nProjectHandle;
		_gdObject = objectGuid;
		_bReadOnly = bReadOnly;
		if (!_bReadOnly)
		{
			_categories = categories;
		}
	}

	public Control BeginEdit(IPropertyViewNodeDescription nodeDescription, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		//IL_0187: Unknown result type (might be due to invalid IL or missing references)
		//IL_0191: Expected O, but got Unknown
		//IL_019c: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b7: Unknown result type (might be due to invalid IL or missing references)
		if (nodeDescription == null)
		{
			throw new ArgumentNullException("nodeDescription");
		}
		object value = nodeDescription.Value;
		Panel panel = new Panel();
		panel.Bounds = nodeDescription.Bounds;
		panel.GotFocus += OnPanelGotFocus;
		bool flag = _categories != null && _categories.Length != 0;
		int width = 0;
		if (flag)
		{
			width = 24;
		}
		Button button = new Button();
		button.FlatStyle = FlatStyle.Standard;
		button.Text = "...";
		button.Size = new Size(width, panel.Bounds.Height);
		button.Location = new Point(panel.Bounds.Width - button.Size.Width, 0);
		button.Font = nodeDescription.Font;
		button.Click += OnButtonClick;
		button.Visible = flag;
		ISingleLineIECTextEditor val = APEnvironment.CreateSingleLineIECTextEditor();
		val.InputAssistantCategories = _categories;
		val.BackColor = nodeDescription.BackColor;
		val.Bounds = new Rectangle(0, 0, panel.Bounds.Width - button.Bounds.Width, panel.Bounds.Height);
		val.Font = nodeDescription.Font;
		val.ForeColor = nodeDescription.ForeColor;
		val.Text = ((cImmediate != 0) ? cImmediate.ToString() : ((value != null) ? value.ToString() : string.Empty));
		val.SetIntelliSenseItemsCallback(new IntelliSenseItemsCallback(EditorIntelliSenseItemsCallback));
		if (val is ISingleLineIECTextEditor2)
		{
			((ISingleLineIECTextEditor2)val).ReadOnly = _bReadOnly;
		}
		if (val is ISingleLineIECTextEditor8)
		{
			((ISingleLineIECTextEditor8)val).ConsiderIntelliSenseOptions = true;
		}
		if (cImmediate == '\0')
		{
			val.SelectAll();
		}
		else
		{
			val.Select(1, 0);
		}
		panel.Tag = val;
		button.Tag = val;
		panel.Controls.Add(val.Control);
		panel.Controls.Add(button);
		return panel;
	}

	public object AcceptEdit(IPropertyViewNodeDescription nodeDescription, Control control)
	{
		object tag = control.Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		if (val != null)
		{
			string text = val.Text;
			if (val is IDisposable disposable)
			{
				disposable.Dispose();
			}
			return text;
		}
		return null;
	}

	public bool OneClickEdit(IPropertyViewNodeDescription nodeDescription, int nColumnIndex)
	{
		return false;
	}

	public void SetPositionOffset(long lPositionOffset, Control control)
	{
		object tag = control.Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		int nOffset = 0;
		int nLength = 0;
		ControlPositionHelper.SplitPosition(lPositionOffset, out nOffset, out nLength);
		if (val != null)
		{
			val.Select(nOffset, nLength);
		}
	}

	public long GetPositionOffset(Control control)
	{
		object tag = control.Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		int nOffset = 0;
		int nLength = 0;
		if (val != null)
		{
			nOffset = val.SelectionStart;
			nLength = val.SelectionLength;
		}
		return ControlPositionHelper.CombinePosition(nOffset, nLength);
	}

	private void OnPanelGotFocus(object sender, EventArgs e)
	{
		object tag = ((Control)sender).Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		if (val != null)
		{
			val.Control.Focus();
		}
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		PerformButtonClick(sender as Control, sender as Control);
	}

	private void EditorIntelliSenseItemsCallback(string stAccessPath, out Icon[] icons, out string[] texts, out string[] descriptions, out bool bIncludeKeywordsIfAppropriate)
	{
		icons = null;
		texts = null;
		descriptions = null;
		bIncludeKeywordsIfAppropriate = false;
		if (stAccessPath == null || stAccessPath.Trim().Length == 0 || stAccessPath == ".")
		{
			IInputAssistantCategory[] categories = _categories;
			IIntelliSenseBuilder obj = APEnvironment.CreateIntelliSenseBuilder();
			obj.Categories = categories;
			IInputAssistantItem[] items = obj.GetItems("", _nProjectHandle, _gdObject);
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
		IIdentifierInfo[] array = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetPrecompileContext(Guid.Empty).FindSubelements(_gdObject, stAccessPath, (FindSubelementsFlags)8, ref flag);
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

	public IInputAssistantCategory[] GetInputAssistantCategories()
	{
		return _categories;
	}

	public void InputAssistantCompleted(string stText)
	{
	}

	public Control PerformButtonClick(IWin32Window owner, Control control)
	{
		if (control == null)
		{
			return null;
		}
		object tag = control.Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		if (val == null)
		{
			return null;
		}
		if (APEnvironment.Engine.Projects.PrimaryProject == null)
		{
			return null;
		}
		IInputAssistantService obj = APEnvironment.CreateInputAssistantService();
		Debug.Assert(obj != null);
		string text = obj.Invoke(_categories, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, _nProjectHandle, _gdObject, owner);
		if (text != null)
		{
			val.Text = text;
		}
		val.Control.Focus();
		return null;
	}

	public bool IsTextEditable(Control control)
	{
		return true;
	}

	public string ConvertToString(Control control)
	{
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((control != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val == null)
		{
			return string.Empty;
		}
		return val.Text;
	}

	public void ConvertFromString(string stText, Control control)
	{
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((control != null) ? /*isinst with value type is only supported in some contexts*/: null);
		if (val != null)
		{
			val.Text = stText;
		}
	}
}
