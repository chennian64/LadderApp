#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ParameterValueEditor : ITreeTableViewEditor
{
	private static readonly ParameterValueEditor s_singleton = new ParameterValueEditor();

	private IInputAssistantCategory[] _categories;

	private Guid _objectGuid = Guid.Empty;

	private int _nProjectHandle = -1;

	public static ITreeTableViewEditor Singleton => s_singleton;

	public Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete)
	{
		//IL_0207: Unknown result type (might be due to invalid IL or missing references)
		//IL_0211: Expected O, but got Unknown
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		ParameterNode parameterNode = node.View.GetModelNode(node) as ParameterNode;
		Panel panel = new Panel();
		panel.Bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.Editable);
		panel.GotFocus += OnPanelGotFocus;
		Button button = new Button();
		button.FlatStyle = FlatStyle.Standard;
		button.Text = "...";
		button.Size = new Size(24, panel.Bounds.Height);
		button.Location = new Point(panel.Bounds.Width - button.Size.Width, 0);
		button.Font = view.Font;
		button.Click += OnButtonClick;
		ISingleLineIECTextEditor8 val = APEnvironment.CreateSingleLineIECTextEditor();
		Debug.Assert(val != null);
		_categories = ((ICFCItem)parameterNode.Parameter).InputAssistantCategories;
		Debug.Assert(_categories != null);
		if (node.View.Model is ParameterModel)
		{
			_objectGuid = (node.View.Model as ParameterModel).ObjectGuid;
			((ISingleLineIECTextEditor5)val).InputAssistantGuid = _objectGuid;
			_nProjectHandle = (node.View.Model as ParameterModel).ProjectHandle;
		}
		val.ConsiderIntelliSenseOptions = true;
		((ISingleLineIECTextEditor)val).InputAssistantCategories = _categories;
		((ISingleLineIECTextEditor)val).BackColor = view.BackColor;
		((ISingleLineIECTextEditor)val).Bounds = new Rectangle(0, 0, panel.Bounds.Width - button.Bounds.Width, panel.Bounds.Height);
		((ISingleLineIECTextEditor)val).Font = view.Font;
		((ISingleLineIECTextEditor)val).ForeColor = view.ForeColor;
		((ISingleLineIECTextEditor)val).Text = ((cImmediate != 0) ? cImmediate.ToString() : ((parameterNode != null) ? parameterNode.GetValue(2).ToString() : string.Empty));
		((ISingleLineIECTextEditor)val).SetIntelliSenseItemsCallback(new IntelliSenseItemsCallback(EditorIntelliSenseItemsCallback));
		if (cImmediate == '\0')
		{
			((ISingleLineIECTextEditor)val).SelectAll();
		}
		else
		{
			((ISingleLineIECTextEditor)val).Select(1, 0);
		}
		panel.Tag = val;
		button.Tag = val;
		panel.Controls.Add(((ISingleLineIECTextEditor)val).Control);
		panel.Controls.Add(button);
		return panel;
	}

	public object AcceptEdit(TreeTableViewNode node, Control control)
	{
		object tag = control.Tag;
		object obj = ((tag is ISingleLineIECTextEditor) ? tag : null);
		string text = ((ISingleLineIECTextEditor)obj).Text;
		if (obj is IDisposable disposable)
		{
			disposable.Dispose();
		}
		if (string.IsNullOrEmpty(text))
		{
			return string.Empty;
		}
		return text;
	}

	public bool OneClickEdit(TreeTableViewNode node, int nColumnIndex)
	{
		return true;
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		object tag = ((Control)sender).Tag;
		ISingleLineIECTextEditor val = (ISingleLineIECTextEditor)((tag is ISingleLineIECTextEditor) ? tag : null);
		if (val != null && ((IEngine)APEnvironment.Engine).Projects.PrimaryProject != null)
		{
			IInputAssistantService obj = APEnvironment.CreateInputAssistantService();
			Debug.Assert(obj != null);
			IInputAssistantCategory[] inputAssistantCategories = val.InputAssistantCategories;
			string text = obj.Invoke(inputAssistantCategories, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle, Guid.Empty, (IWin32Window)(Control)sender);
			if (text != null)
			{
				val.Text = text;
			}
			val.Control.Focus();
		}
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

	private void EditorIntelliSenseItemsCallback(string stAccessPath, out Icon[] icons, out string[] texts, out string[] descriptions, out bool bIncludeKeywordsIfAppropriate)
	{
		icons = null;
		texts = null;
		descriptions = null;
		bIncludeKeywordsIfAppropriate = false;
		if (stAccessPath == null || stAccessPath.Trim().Length == 0 || stAccessPath == ".")
		{
			IIntelliSenseBuilder obj = APEnvironment.CreateIntelliSenseBuilder();
			obj.Categories = _categories;
			LList<IInputAssistantItem> lList = new LList<IInputAssistantItem>(obj.GetItems("", _nProjectHandle, _objectGuid));
			int count = lList.Count;
			icons = new Icon[count];
			texts = new string[count];
			descriptions = new string[count];
			for (int i = 0; i < count; i++)
			{
				IInputAssistantItem obj2 = lList[i];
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
		IIdentifierInfo[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetPrecompileContext(Guid.Empty).FindSubelements(Guid.Empty, stAccessPath, (FindSubelementsFlags)8, ref flag);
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
}
