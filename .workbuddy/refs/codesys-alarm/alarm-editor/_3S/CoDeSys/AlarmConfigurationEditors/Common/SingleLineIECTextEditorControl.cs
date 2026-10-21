using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.Layout;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

public class SingleLineIECTextEditorControl : UserControl
{
	private class SingleLineIECTextEditorControlLayoutEngine : LayoutEngine
	{
		public override bool Layout(object container, LayoutEventArgs layoutEventArgs)
		{
			SingleLineIECTextEditorControl singleLineIECTextEditorControl = (SingleLineIECTextEditorControl)container;
			int width = singleLineIECTextEditorControl.Bounds.Width;
			int height = singleLineIECTextEditorControl.Bounds.Height;
			int num = height;
			Rectangle bounds = singleLineIECTextEditorControl._tbBorder.Bounds;
			int num2 = 4;
			int num4 = (bounds.Width = width - num - num2);
			bounds.X = 0;
			bounds.Y = 0;
			bounds.Height = num;
			singleLineIECTextEditorControl._tbBorder.SetBounds(bounds.X, bounds.Y, bounds.Width, bounds.Height);
			bounds = singleLineIECTextEditorControl._btLaunchInputAssistant.Bounds;
			bounds.Width = num;
			bounds.X = num4 + num2;
			bounds.Y = 0;
			bounds.Height = num;
			singleLineIECTextEditorControl._btLaunchInputAssistant.SetBounds(bounds.X, bounds.Y, bounds.Width, bounds.Height);
			bounds = ((singleLineIECTextEditorControl._iecTextEditor != null) ? singleLineIECTextEditorControl._iecTextEditor.Bounds : singleLineIECTextEditorControl._tbIecTextEditorPlaceholder.Bounds);
			bounds.X = 2;
			bounds.Y = 4;
			bounds.Width = num4 - 4;
			bounds.Height = height - 6;
			if (singleLineIECTextEditorControl._iecTextEditor != null)
			{
				singleLineIECTextEditorControl._iecTextEditor.Bounds = bounds;
				singleLineIECTextEditorControl._tbBorder.BackColor = singleLineIECTextEditorControl._iecTextEditor.BackColor;
			}
			return false;
		}
	}

	internal const int BUTTON_WIDTH = 23;

	internal const int BUTTON_SPACE = 6;

	private ISingleLineIECTextEditor _iecTextEditor;

	private int _iProjectHandle;

	private Guid _applObjectGuid;

	private IInputAssistantCategory[] _intelliSenseCategories;

	private ToolTip _toolTip;

	private TextBox _tbIecTextEditorPlaceholder;

	private Button _btLaunchInputAssistant;

	private TextBox _tbBorder;

	private IContainer components;

	private float _fScaleFactorX;

	private float _fScaleFactorY;

	private SingleLineIECTextEditorControlLayoutEngine _layoutEngine;

	private IAlarmObjectEditorModelListener _alarmObjectEditorModelListener;

	private AbstractTreeTableModel _treeTableModel;

	internal ISingleLineIECTextEditor SingleLineIECTextEditor => _iecTextEditor;

	private int ButtonWidth => ScaleHorizontally(23);

	private int ButtonSpace => ScaleHorizontally(6);

	internal Button LaunchInputAssistantButton => _btLaunchInputAssistant;

	public override string Text
	{
		get
		{
			string empty = string.Empty;
			if (_iecTextEditor != null)
			{
				empty = _iecTextEditor.Text;
			}
			return empty;
		}
		set
		{
			try
			{
				if (_iecTextEditor != null)
				{
					if (value == null)
					{
						_iecTextEditor.Text = string.Empty;
					}
					else
					{
						_iecTextEditor.Text = value;
					}
				}
			}
			catch
			{
			}
		}
	}

	internal int SelectionStart
	{
		get
		{
			if (_iecTextEditor == null)
			{
				return 0;
			}
			return _iecTextEditor.SelectionStart;
		}
	}

	internal int SelectionLength
	{
		get
		{
			if (_iecTextEditor == null)
			{
				return 0;
			}
			return _iecTextEditor.SelectionLength;
		}
	}

	public override LayoutEngine LayoutEngine
	{
		get
		{
			if (_layoutEngine == null)
			{
				_layoutEngine = new SingleLineIECTextEditorControlLayoutEngine();
			}
			return _layoutEngine;
		}
	}

	public SingleLineIECTextEditorControl()
	{
		SizeF scalingFactors = ScalingMeasuringForm.ScalingFactors;
		_fScaleFactorX = scalingFactors.Width;
		_fScaleFactorY = scalingFactors.Height;
		InitializeComponent();
		base.EnabledChanged += SingleLineIECTextEditorControl_EnabledChanged;
	}

	private int ScaleHorizontally(int iWidth)
	{
		return (int)((float)iWidth * _fScaleFactorX);
	}

	private int ScaleVertically(int iHeight)
	{
		return (int)((float)iHeight * _fScaleFactorY);
	}

	private void SingleLineIECTextEditorControl_EnabledChanged(object sender, EventArgs e)
	{
		string empty = string.Empty;
		Font font = null;
		if (base.Enabled)
		{
			if (_iecTextEditor != null)
			{
				_iecTextEditor.Control.Visible = true;
			}
			if (_tbBorder != null)
			{
				_tbBorder.BackColor = Color.White;
			}
			return;
		}
		if (_iecTextEditor != null)
		{
			_iecTextEditor.Control.Visible = false;
			empty = _iecTextEditor.Text;
			font = _iecTextEditor.Font;
		}
		if (_tbBorder != null)
		{
			_tbBorder.BackColor = AlarmObjectEditorView.DISABLED_TABLE_BACKGROUND_COLOR;
			_tbBorder.Text = empty;
			if (font != null)
			{
				_tbBorder.Font = font;
			}
		}
	}

	internal void AttachEventHandler(EventHandler eventHandler)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		if (_iecTextEditor is ISingleLineIECTextEditor3)
		{
			((ISingleLineIECTextEditor3)_iecTextEditor).TextChanged += eventHandler.Invoke;
		}
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void On_GotFocus(object sender, EventArgs e)
	{
		_alarmObjectEditorModelListener.FocusGot(this, _treeTableModel, -1);
	}

	private void On_LostFocus(object sender, EventArgs e)
	{
		_alarmObjectEditorModelListener.FocusLost(this, _treeTableModel);
	}

	private void On_CaretPositionChanged(object sender, int iCaretPosition)
	{
		_alarmObjectEditorModelListener.FocusGot(this, _treeTableModel, iCaretPosition);
	}

	internal void InitializeIntellisense(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intelliSenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener, AbstractTreeTableModel treeTableModel)
	{
		InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategories, intelliSenseCategories, alarmObjectEditorModelListener);
		_treeTableModel = treeTableModel;
	}

	internal void InitializeIntellisense(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategories, IInputAssistantCategory[] intelliSenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Expected O, but got Unknown
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_009a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a4: Expected O, but got Unknown
		if (_iecTextEditor == null)
		{
			_intelliSenseCategories = intelliSenseCategories;
			_iecTextEditor = APEnvironment.CreateSingleLineIECTextEditor();
			_iecTextEditor.InputAssistantCategories = inputAssistantCategories;
			_iecTextEditor.SetIntelliSenseItemsCallback(new IntelliSenseItemsCallback(EditorIntelliSenseItemsCallback));
			if (_iecTextEditor is ISingleLineIECTextEditor6)
			{
				((ISingleLineIECTextEditor6)_iecTextEditor).AcceptsTab = false;
			}
			ISingleLineIECTextEditor iecTextEditor = _iecTextEditor;
			ISingleLineIECTextEditor9 val = (ISingleLineIECTextEditor9)(object)((iecTextEditor is ISingleLineIECTextEditor9) ? iecTextEditor : null);
			if (val != null)
			{
				val.GotFocus += On_GotFocus;
				val.LostFocus += On_LostFocus;
				val.CaretUpdated += new CaretUpdateCallback(On_CaretPositionChanged);
			}
			_alarmObjectEditorModelListener = alarmObjectEditorModelListener;
			int num = ScaleHorizontally(2);
			int num2 = ScaleHorizontally(4);
			int num3 = ScaleVertically(2);
			int num4 = ScaleVertically(4);
			Rectangle bounds = new Rectangle(_tbIecTextEditorPlaceholder.Bounds.X + num, _tbIecTextEditorPlaceholder.Bounds.Y + num3, _tbIecTextEditorPlaceholder.Bounds.Width - num2, _tbIecTextEditorPlaceholder.Bounds.Height - num4);
			_iecTextEditor.Bounds = bounds;
			_iecTextEditor.Text = _tbIecTextEditorPlaceholder.Text;
			_iecTextEditor.Font = _tbIecTextEditorPlaceholder.Font;
			_iecTextEditor.ForeColor = _tbIecTextEditorPlaceholder.ForeColor;
			_iecTextEditor.BackColor = _tbIecTextEditorPlaceholder.BackColor;
			if (_btLaunchInputAssistant != null)
			{
				_btLaunchInputAssistant.FlatStyle = FlatStyle.Standard;
				_btLaunchInputAssistant.Text = "...";
				_btLaunchInputAssistant.Click += OnButtonClick;
			}
			_iecTextEditor.Control.TabIndex = 0;
			_btLaunchInputAssistant.TabIndex = 1;
			_tbIecTextEditorPlaceholder.Parent.Controls.Add(_iecTextEditor.Control);
			_tbIecTextEditorPlaceholder.Parent.Controls.Remove(_tbIecTextEditorPlaceholder);
			_iecTextEditor.Control.BringToFront();
			_tbBorder.Bounds = _tbIecTextEditorPlaceholder.Bounds;
			_iProjectHandle = iProjectHandle;
			_applObjectGuid = applObjectGuid;
		}
	}

	internal void SetIECTextEditorBounds(Rectangle bounds)
	{
		_tbBorder.Bounds = bounds;
		int num = ScaleHorizontally(2);
		int num2 = ScaleHorizontally(4);
		int num3 = ScaleVertically(2);
		int num4 = ScaleVertically(4);
		Rectangle bounds2 = new Rectangle(bounds.X + num, bounds.Y + num3, bounds.Width - num2, bounds.Height - num4);
		_iecTextEditor.Bounds = bounds2;
		_iecTextEditor.Control.BringToFront();
		Rectangle bounds3 = _btLaunchInputAssistant.Bounds;
		bounds3.Y = bounds.Y;
		bounds3.Height = bounds.Height - 1;
		bounds3.Width = ButtonWidth;
		bounds3.X = bounds.Width + ButtonSpace;
		_btLaunchInputAssistant.Bounds = bounds3;
	}

	internal void SetBounds(Rectangle bounds)
	{
		base.Bounds = bounds;
		int num = ScaleHorizontally(6);
		int num2 = ScaleHorizontally(2);
		Rectangle empty = Rectangle.Empty;
		if (_iecTextEditor == null)
		{
			empty = _tbIecTextEditorPlaceholder.Bounds;
			empty.Width = bounds.Width - ButtonWidth - ButtonSpace - num;
			_tbIecTextEditorPlaceholder.Bounds = empty;
		}
		else
		{
			empty = _iecTextEditor.Control.Bounds;
			empty.Width = bounds.Width - ButtonWidth - ButtonSpace - num;
			_iecTextEditor.Control.Bounds = empty;
		}
		empty = _tbBorder.Bounds;
		empty.Width = bounds.Width - ButtonWidth - ButtonSpace - num2;
		_tbBorder.Bounds = empty;
	}

	private void OnButtonClick(object sender, EventArgs e)
	{
		if (0 > _iProjectHandle || APEnvironment.Engine.Projects.PrimaryProject == null)
		{
			return;
		}
		int num = _iProjectHandle;
		if (num < 0)
		{
			num = APEnvironment.Engine.Projects.PrimaryProject.Handle;
		}
		IInputAssistantService val = APEnvironment.CreateInputAssistantService();
		if (val != null)
		{
			string text = val.Invoke(_iecTextEditor.InputAssistantCategories, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, (IInputAssistantArgumentsFormatter)null, num, _applObjectGuid, (IWin32Window)(Control)sender);
			if (text != null)
			{
				Text = text;
				_iecTextEditor.Select(Text.Length, 0);
			}
			_iecTextEditor.Control.Focus();
		}
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._tbIecTextEditorPlaceholder = new System.Windows.Forms.TextBox();
		this._btLaunchInputAssistant = new System.Windows.Forms.Button();
		this._tbBorder = new System.Windows.Forms.TextBox();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._tbIecTextEditorPlaceholder, "_tbIecTextEditorPlaceholder");
		this._tbIecTextEditorPlaceholder.Name = "_tbIecTextEditorPlaceholder";
		componentResourceManager.ApplyResources(this._btLaunchInputAssistant, "_btLaunchInputAssistant");
		this._btLaunchInputAssistant.Name = "_btLaunchInputAssistant";
		this._btLaunchInputAssistant.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this._tbBorder, "_tbBorder");
		this._tbBorder.Name = "_tbBorder";
		base.Controls.Add(this._tbIecTextEditorPlaceholder);
		base.Controls.Add(this._btLaunchInputAssistant);
		base.Controls.Add(this._tbBorder);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "SingleLineIECTextEditorControl";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	internal void Focus(short sPositionOffset, int iLength)
	{
		_iecTextEditor.Control.Focus();
		Select(sPositionOffset, iLength);
	}

	public void SelectAll()
	{
		_iecTextEditor.SelectAll();
	}

	internal void Select(int nStart, int nLength)
	{
		try
		{
			int length = _iecTextEditor.Text.Length;
			if (nStart + nLength < length)
			{
				_iecTextEditor.Select(nStart, nLength);
			}
			else
			{
				_iecTextEditor.SelectAll();
			}
		}
		catch
		{
		}
	}

	internal void SetCursorToEnd()
	{
		int length = _iecTextEditor.Text.Length;
		_iecTextEditor.Select(length, 0);
	}

	internal void SetUserInputCallback(UserInputCallback callback)
	{
		if (_iecTextEditor != null)
		{
			_iecTextEditor.SetUserInputCallback(callback);
		}
	}

	private void EditorIntelliSenseItemsCallback(string stAccessPath, out Icon[] icons, out string[] texts, out string[] descriptions, out bool bIncludeKeywordsIfAppropriate)
	{
		bIncludeKeywordsIfAppropriate = false;
		icons = null;
		texts = null;
		descriptions = null;
		IIntelliSenseBuilder obj = APEnvironment.CreateIntelliSenseBuilder();
		obj.Categories = _intelliSenseCategories;
		_ = string.Empty;
		IInputAssistantItem[] items = obj.GetItems(stAccessPath, _iProjectHandle, _applObjectGuid);
		if (items == null)
		{
			return;
		}
		List<Icon> list = new List<Icon>(items.Length);
		List<string> list2 = new List<string>(items.Length);
		List<string> list3 = new List<string>(items.Length);
		for (int i = 0; i < items.Length; i++)
		{
			list.Add(items[i].Icon);
			list2.Add(items[i].Name);
			string item = string.Empty;
			IInputAssistantItem obj2 = items[i];
			IInputAssistantItem2 val = (IInputAssistantItem2)(object)((obj2 is IInputAssistantItem2) ? obj2 : null);
			if (val != null && val.Comment != null)
			{
				item = val.Comment;
			}
			list3.Add(item);
		}
		icons = list.ToArray();
		texts = list2.ToArray();
		descriptions = list3.ToArray();
	}
}
