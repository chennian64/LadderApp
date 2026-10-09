using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public class PropertiesComparisonView : Form
{
	private IContainer components;

	private TreeTableView _treeTableView;

	private Button _buttonOK;

	public PropertiesComparisonView()
	{
		InitializeComponent();
	}

	internal void Initialize(IDiffItem[] diffAttributes, ISFCImplementationObject sfcImplObjLeft, ISFCImplementationObject sfcImplObjRight, string stLeftColumnTitle, string stRightColumnTitle)
	{
		_treeTableView.Model = new AttributesModel(diffAttributes, sfcImplObjLeft, sfcImplObjRight, stLeftColumnTitle, stRightColumnTitle);
		if (_treeTableView.Nodes.Count > 0)
		{
			_treeTableView.Nodes[0].Selected = true;
			_treeTableView.Nodes[0].Focus(0);
		}
		UpdateColumnWidths();
	}

	private void OnModelChanged(object sender, TreeTableModelEventArgs e)
	{
		UpdateColumnWidths();
	}

	private void UpdateColumnWidths()
	{
		for (int num = _treeTableView.Columns.Count - 1; num >= 0; num--)
		{
			_treeTableView.AdjustColumnWidth(num, bConsiderHeaderText: true);
		}
	}

	private void _buttonOK_Click(object sender, EventArgs e)
	{
		Close();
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.PropertiesComparisonView));
		this._treeTableView = new _3S.CoDeSys.Controls.Controls.TreeTableView();
		this._buttonOK = new System.Windows.Forms.Button();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._treeTableView, "_treeTableView");
		this._treeTableView.BackColor = System.Drawing.SystemColors.Window;
		this._treeTableView.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._treeTableView.DoNotShrinkColumnsAutomatically = false;
		this._treeTableView.ForceFocusOnClick = false;
		this._treeTableView.GridLines = false;
		this._treeTableView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Nonclickable;
		this._treeTableView.HideSelection = false;
		this._treeTableView.ImmediateEdit = false;
		this._treeTableView.Indent = 20;
		this._treeTableView.KeepColumnWidthsAdjusted = false;
		this._treeTableView.Model = null;
		this._treeTableView.MultiSelect = true;
		this._treeTableView.Name = "_treeTableView";
		this._treeTableView.NoSearchStrings = false;
		this._treeTableView.OpenEditOnDblClk = false;
		this._treeTableView.ReadOnly = false;
		this._treeTableView.Scrollable = true;
		this._treeTableView.ShowLines = false;
		this._treeTableView.ShowPlusMinus = false;
		this._treeTableView.ShowRootLines = false;
		this._treeTableView.ToggleOnDblClk = false;
		componentResourceManager.ApplyResources(this._buttonOK, "_buttonOK");
		this._buttonOK.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		this._buttonOK.Name = "_buttonOK";
		this._buttonOK.UseVisualStyleBackColor = true;
		this._buttonOK.Click += new System.EventHandler(_buttonOK_Click);
		base.AcceptButton = this._buttonOK;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._buttonOK;
		base.Controls.Add(this._buttonOK);
		base.Controls.Add(this._treeTableView);
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "PropertiesComparisonView";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.ResumeLayout(false);
	}
}
