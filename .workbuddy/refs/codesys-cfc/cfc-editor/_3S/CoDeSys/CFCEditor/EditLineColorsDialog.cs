using System;
using System.ComponentModel;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

public class EditLineColorsDialog : Form
{
	private LineColorModel _model = new LineColorModel();

	private LList<TypeClass> _exceptedTypes = new LList<TypeClass>();

	private LHashSet<TypeClass> _firstLevelTypes = new LHashSet<TypeClass>();

	private IContainer components;

	private GroupBox groupBox1;

	private Button _btnCancel;

	private Button _btnOk;

	private TreeTableView _listView;

	private Button _btnAddColor;

	private Button _btnRemoveColor;

	private ContextMenuStrip _contextMenuStrip;

	public EditLineColorsDialog()
	{
		InitializeComponent();
		_listView.Model = _model;
		_listView.DistributeColumnWidths(30, 70);
		_listView.FitToControl(bWithHeader: true, bLastColumnOnly: true);
		_exceptedTypes.Add((TypeClass)29);
		_exceptedTypes.Add((TypeClass)30);
		_exceptedTypes.Add((TypeClass)31);
		_exceptedTypes.Add((TypeClass)32);
		_exceptedTypes.Add((TypeClass)33);
		_exceptedTypes.Add((TypeClass)34);
		_exceptedTypes.Add((TypeClass)35);
		_exceptedTypes.Add((TypeClass)36);
	}

	private void OnAddColorClick(object sender, EventArgs e)
	{
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		_firstLevelTypes.Add((TypeClass)0);
		_firstLevelTypes.Add((TypeClass)7);
		_firstLevelTypes.Add((TypeClass)1);
		_firstLevelTypes.Add((TypeClass)2);
		_firstLevelTypes.Add((TypeClass)3);
		_firstLevelTypes.Add((TypeClass)14);
		if (_contextMenuStrip.Items.Count == 0)
		{
			try
			{
				Cursor = Cursors.WaitCursor;
				foreach (TypeClass firstLevelType in _firstLevelTypes)
				{
					TypeClass current = firstLevelType;
					ToolStripMenuItem toolStripMenuItem = new ToolStripMenuItem(((object)(TypeClass)(ref current)).ToString());
					toolStripMenuItem.Tag = current;
					toolStripMenuItem.Click += OnAddType;
					_contextMenuStrip.Items.Add(toolStripMenuItem);
				}
				ToolStripMenuItem toolStripMenuItem2 = new ToolStripMenuItem(Strings.More);
				toolStripMenuItem2.DropDownOpening += OnSecondLevelDropDownOpening;
				_contextMenuStrip.Items.Add(new ToolStripSeparator());
				_contextMenuStrip.Items.Add(toolStripMenuItem2);
			}
			finally
			{
				Cursor = Cursors.Default;
			}
		}
		_contextMenuStrip.Show(_btnAddColor, new Point(_btnAddColor.Width + 1, 0));
	}

	private void OnSecondLevelDropDownOpening(object sender, EventArgs e)
	{
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		//IL_008f: Unknown result type (might be due to invalid IL or missing references)
		if (!(sender is ToolStripMenuItem { HasDropDownItems: false } toolStripMenuItem))
		{
			return;
		}
		foreach (TypeClass item in from TypeClass p in Enum.GetValues(typeof(TypeClass))
			orderby ((object)(TypeClass)(ref p)).ToString()
			select p)
		{
			TypeClass current = item;
			if (!_exceptedTypes.Contains(current) && !_firstLevelTypes.Contains(current))
			{
				ToolStripMenuItem toolStripMenuItem2 = new ToolStripMenuItem(((object)(TypeClass)(ref current)).ToString());
				toolStripMenuItem2.Tag = current;
				toolStripMenuItem2.Click += OnAddType;
				toolStripMenuItem.DropDownItems.Add(toolStripMenuItem2);
			}
		}
	}

	private void OnAddType(object sender, EventArgs e)
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		TypeClass? val = ((sender is ToolStripMenuItem toolStripMenuItem) ? new TypeClass?((TypeClass)toolStripMenuItem.Tag) : null);
		if (val.HasValue)
		{
			ITreeTableNode modelNode = _model.AddType(val.Value);
			TreeTableViewNode viewNode = _listView.GetViewNode(modelNode);
			if (viewNode != null)
			{
				_listView.DeselectAll();
				viewNode.Selected = true;
				viewNode.Focus(1);
				viewNode.BeginEdit(1);
			}
		}
	}

	private void OnRemoveColorButtonClick(object sender, EventArgs e)
	{
		LList<LineColorTreeTableNode> lList = new LList<LineColorTreeTableNode>();
		foreach (TreeTableViewNode selectedNode in _listView.SelectedNodes)
		{
			if (_listView.GetModelNode(selectedNode) is LineColorTreeTableNode item)
			{
				lList.Add(item);
			}
		}
		_model.RemoveNodes(lList);
	}

	public LDictionary<TypeClass, Color> GetDefinedColors()
	{
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		LDictionary<TypeClass, Color> lDictionary = new LDictionary<TypeClass, Color>();
		for (int i = 0; i < _model.Sentinel.ChildCount; i++)
		{
			if (_model.Sentinel.GetChild(i) is LineColorTreeTableNode lineColorTreeTableNode)
			{
				lDictionary[lineColorTreeTableNode.Type] = lineColorTreeTableNode.Color;
			}
		}
		return lDictionary;
	}

	public void Initialize(LDictionary<TypeClass, Color> definedTypes)
	{
		_model.Initialize(definedTypes);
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.EditLineColorsDialog));
		this.groupBox1 = new System.Windows.Forms.GroupBox();
		this._btnAddColor = new System.Windows.Forms.Button();
		this._btnRemoveColor = new System.Windows.Forms.Button();
		this._listView = new _3S.CoDeSys.Controls.Controls.TreeTableView();
		this._btnCancel = new System.Windows.Forms.Button();
		this._btnOk = new System.Windows.Forms.Button();
		this._contextMenuStrip = new System.Windows.Forms.ContextMenuStrip(this.components);
		this.groupBox1.SuspendLayout();
		base.SuspendLayout();
		this.groupBox1.Controls.Add(this._btnAddColor);
		this.groupBox1.Controls.Add(this._btnRemoveColor);
		this.groupBox1.Controls.Add(this._listView);
		componentResourceManager.ApplyResources(this.groupBox1, "groupBox1");
		this.groupBox1.Name = "groupBox1";
		this.groupBox1.TabStop = false;
		componentResourceManager.ApplyResources(this._btnAddColor, "_btnAddColor");
		this._btnAddColor.Name = "_btnAddColor";
		this._btnAddColor.UseVisualStyleBackColor = true;
		this._btnAddColor.Click += new System.EventHandler(OnAddColorClick);
		componentResourceManager.ApplyResources(this._btnRemoveColor, "_btnRemoveColor");
		this._btnRemoveColor.Name = "_btnRemoveColor";
		this._btnRemoveColor.UseVisualStyleBackColor = true;
		this._btnRemoveColor.Click += new System.EventHandler(OnRemoveColorButtonClick);
		componentResourceManager.ApplyResources(this._listView, "_listView");
		this._listView.BackColor = System.Drawing.SystemColors.Window;
		this._listView.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._listView.DoNotShrinkColumnsAutomatically = true;
		this._listView.ForceFocusOnClick = false;
		this._listView.GridLines = false;
		this._listView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Nonclickable;
		this._listView.HideSelection = false;
		this._listView.ImmediateEdit = false;
		this._listView.Indent = 20;
		this._listView.KeepColumnWidthsAdjusted = true;
		this._listView.Model = null;
		this._listView.MultiSelect = true;
		this._listView.Name = "_listView";
		this._listView.OpenEditOnDblClk = true;
		this._listView.ReadOnly = false;
		this._listView.Scrollable = true;
		this._listView.ShowLines = false;
		this._listView.ShowPlusMinus = false;
		this._listView.ShowRootLines = false;
		this._listView.ToggleOnDblClk = false;
		this._btnCancel.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._btnCancel, "_btnCancel");
		this._btnCancel.Name = "_btnCancel";
		this._btnCancel.UseVisualStyleBackColor = true;
		this._btnOk.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._btnOk, "_btnOk");
		this._btnOk.Name = "_btnOk";
		this._btnOk.UseVisualStyleBackColor = true;
		this._contextMenuStrip.Name = "_contextMenuStrip";
		componentResourceManager.ApplyResources(this._contextMenuStrip, "_contextMenuStrip");
		base.AcceptButton = this._btnOk;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._btnCancel;
		base.Controls.Add(this._btnOk);
		base.Controls.Add(this._btnCancel);
		base.Controls.Add(this.groupBox1);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "EditLineColorsDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		this.groupBox1.ResumeLayout(false);
		base.ResumeLayout(false);
	}
}
