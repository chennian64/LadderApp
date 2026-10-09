#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCObject;

public class FlagsControl : UserControl
{
	private TreeTableView _flagsTreeTableView;

	private FlagsProvider _provider;

	private Container components;

	public FlagsProvider Provider
	{
		get
		{
			return _provider;
		}
		set
		{
			_provider = value;
		}
	}

	public bool ReadOnly
	{
		get
		{
			return _flagsTreeTableView.ReadOnly;
		}
		set
		{
			_flagsTreeTableView.ReadOnly = value;
			if (value)
			{
				_flagsTreeTableView.ForeColor = SystemColors.GrayText;
			}
			else
			{
				_flagsTreeTableView.ForeColor = Color.Black;
			}
		}
	}

	public FlagsTreeModel Model => _flagsTreeTableView.Model as FlagsTreeModel;

	public FlagsControl()
	{
		InitializeComponent();
	}

	public void InvalidateModel()
	{
		Model.Invalidate();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	public void Reload()
	{
		Debug.Assert(Provider != null);
		if (Provider != null)
		{
			try
			{
				_flagsTreeTableView.BeginUpdate();
				_flagsTreeTableView.Model = new FlagsTreeModel(Provider);
				_flagsTreeTableView.ExpandAll();
			}
			finally
			{
				_flagsTreeTableView.EndUpdate();
			}
		}
	}

	public void AdjustColumnWidths(bool bAll)
	{
		_flagsTreeTableView.FitToControl(bWithHeader: true, !bAll, bAll);
	}

	private void OnParametersTreeBeforeEdit(object sender, TreeTableViewEditEventArgs e)
	{
		Debug.Assert(Provider != null);
		if (!Provider.GetWriteCopy())
		{
			e.Cancel = true;
		}
	}

	private void OnSizeChanged(object sender, EventArgs e)
	{
		if (sender == this)
		{
			AdjustColumnWidths(bAll: true);
		}
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCObject.FlagsControl));
		this._flagsTreeTableView = new _3S.CoDeSys.Controls.Controls.TreeTableView();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._flagsTreeTableView, "_flagsTreeTableView");
		this._flagsTreeTableView.BackColor = System.Drawing.SystemColors.Window;
		this._flagsTreeTableView.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._flagsTreeTableView.DoNotShrinkColumnsAutomatically = false;
		this._flagsTreeTableView.GridLines = true;
		this._flagsTreeTableView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Clickable;
		this._flagsTreeTableView.HideSelection = false;
		this._flagsTreeTableView.ImmediateEdit = true;
		this._flagsTreeTableView.Indent = 20;
		this._flagsTreeTableView.KeepColumnWidthsAdjusted = false;
		this._flagsTreeTableView.Model = null;
		this._flagsTreeTableView.MultiSelect = false;
		this._flagsTreeTableView.Name = "_flagsTreeTableView";
		this._flagsTreeTableView.OpenEditOnDblClk = true;
		this._flagsTreeTableView.ReadOnly = false;
		this._flagsTreeTableView.Scrollable = true;
		this._flagsTreeTableView.ShowLines = true;
		this._flagsTreeTableView.ShowPlusMinus = false;
		this._flagsTreeTableView.ShowRootLines = false;
		this._flagsTreeTableView.SizeChanged += new System.EventHandler(OnSizeChanged);
		this._flagsTreeTableView.BeforeEdit += new _3S.CoDeSys.Controls.Controls.TreeTableViewEditEventHandler(OnParametersTreeBeforeEdit);
		base.Controls.Add(this._flagsTreeTableView);
		base.Name = "FlagsControl";
		componentResourceManager.ApplyResources(this, "$this");
		base.ResumeLayout(false);
	}
}
