#define DEBUG
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_obj_alarm_storage.htm")]
[AssociatedOnlineHelpTopic("CoDeSys.chm::/alarm_storage_editor.htm")]
public abstract class AbstractAlarmStorageObjectEditorView : AlarmObjectEditorView, IEditorView, IView, IDatabaseFileAlarmStorageObjectEditorModelListener, IAlarmObjectEditorModelListener
{
	private IDatabaseFileAlarmStorageObjectEditorViewListener _databaseFileAlarmStorageObjectEditorViewListener;

	private IEditor _databaseFileAlarmStorageObjectEditor;

	private bool _bFromController;

	private Dictionary<EditorPosition, IObservationType> _mapEditorPositionToIObservationType = new Dictionary<EditorPosition, IObservationType>();

	private Dictionary<AcknowledgeMethod, Bitmap> _mapAcknowledgeMethodBitmaps = new Dictionary<AcknowledgeMethod, Bitmap>();

	private Label _lbSubdirectory;

	private TextBox _tbSubDirectory;

	private GroupBox _gbLimit;

	private RadioButton _rbStorageSize;

	private RadioButton _rbMaxRecordCount;

	private ComboBox _cmbUnit;

	private NumericUpDown _nudStorageSize;

	private NumericUpDown _nudMaxRecordCount;

	private CheckBox _cbCircularBuffer;

	private RadioButton _rbNoLimit;

	private ToolTip toolTip1;

	private IContainer components;

	private ImageTooltip _toolTip1;

	public IEditor Editor => _databaseFileAlarmStorageObjectEditor;

	public Icon LargeIcon => SmallIcon;

	public string Description => _databaseFileAlarmStorageObjectEditorViewListener.Description;

	public string Caption => _databaseFileAlarmStorageObjectEditorViewListener.Caption;

	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), SmallIconName);

	protected abstract string SmallIconName { get; }

	public AbstractAlarmStorageObjectEditorView()
	{
		_databaseFileAlarmStorageObjectEditor = (IEditor)(_databaseFileAlarmStorageObjectEditorViewListener = (IDatabaseFileAlarmStorageObjectEditorViewListener)(base.AlarmObjectEditorViewListener = new DatabaseFileAlarmStorageObjectEditorController(this)));
		InitializeComponent();
		_toolTip1 = new ImageTooltip();
	}

	protected override void Select(long nPosition, int nLength, long lPositionId, short sPositionOffset)
	{
		SetFocus((EditorPosition)lPositionId);
	}

	public bool CanExecuteStandardCommand(Guid commandGuid)
	{
		return _databaseFileAlarmStorageObjectEditorViewListener.CanExecuteStandardCommand(commandGuid);
	}

	public void ExecuteStandardCommand(Guid commandGuid)
	{
		_databaseFileAlarmStorageObjectEditorViewListener.ExecuteStandardCommand(commandGuid);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
	}

	public override bool Equals(object obj)
	{
		AbstractAlarmStorageObjectEditorView abstractAlarmStorageObjectEditorView = obj as AbstractAlarmStorageObjectEditorView;
		bool result = false;
		if (abstractAlarmStorageObjectEditorView != null)
		{
			result = _databaseFileAlarmStorageObjectEditorViewListener.Equals(abstractAlarmStorageObjectEditorView._databaseFileAlarmStorageObjectEditorViewListener);
		}
		return result;
	}

	public override int GetHashCode()
	{
		return _databaseFileAlarmStorageObjectEditorViewListener.GetHashCode();
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.AbstractAlarmStorageObjectEditorView));
		this._lbSubdirectory = new System.Windows.Forms.Label();
		this._tbSubDirectory = new System.Windows.Forms.TextBox();
		this._gbLimit = new System.Windows.Forms.GroupBox();
		this._rbNoLimit = new System.Windows.Forms.RadioButton();
		this._cmbUnit = new System.Windows.Forms.ComboBox();
		this._nudStorageSize = new System.Windows.Forms.NumericUpDown();
		this._nudMaxRecordCount = new System.Windows.Forms.NumericUpDown();
		this._rbStorageSize = new System.Windows.Forms.RadioButton();
		this._rbMaxRecordCount = new System.Windows.Forms.RadioButton();
		this._cbCircularBuffer = new System.Windows.Forms.CheckBox();
		this.toolTip1 = new System.Windows.Forms.ToolTip(this.components);
		this._gbLimit.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._nudStorageSize).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._nudMaxRecordCount).BeginInit();
		base.SuspendLayout();
		resources.ApplyResources(this._lbSubdirectory, "_lbSubdirectory");
		this._lbSubdirectory.Name = "_lbSubdirectory";
		resources.ApplyResources(this._tbSubDirectory, "_tbSubDirectory");
		this._tbSubDirectory.Name = "_tbSubDirectory";
		this._tbSubDirectory.TextChanged += new System.EventHandler(_tbSubDirectory_TextChanged);
		this._gbLimit.Controls.Add(this._rbNoLimit);
		this._gbLimit.Controls.Add(this._cmbUnit);
		this._gbLimit.Controls.Add(this._nudStorageSize);
		this._gbLimit.Controls.Add(this._nudMaxRecordCount);
		this._gbLimit.Controls.Add(this._rbStorageSize);
		this._gbLimit.Controls.Add(this._rbMaxRecordCount);
		resources.ApplyResources(this._gbLimit, "_gbLimit");
		this._gbLimit.Name = "_gbLimit";
		this._gbLimit.TabStop = false;
		resources.ApplyResources(this._rbNoLimit, "_rbNoLimit");
		this._rbNoLimit.Name = "_rbNoLimit";
		this._rbNoLimit.TabStop = true;
		this._rbNoLimit.UseVisualStyleBackColor = true;
		this._rbNoLimit.CheckedChanged += new System.EventHandler(_rbNoLimit_CheckedChanged);
		this._cmbUnit.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbUnit.FormattingEnabled = true;
		resources.ApplyResources(this._cmbUnit, "_cmbUnit");
		this._cmbUnit.Name = "_cmbUnit";
		this._cmbUnit.SelectedIndexChanged += new System.EventHandler(_cmbUnit_SelectedIndexChanged);
		resources.ApplyResources(this._nudStorageSize, "_nudStorageSize");
		this._nudStorageSize.Maximum = new decimal(new int[4] { -1, -1, 0, 0 });
		this._nudStorageSize.Name = "_nudStorageSize";
		this._nudStorageSize.ValueChanged += new System.EventHandler(_nudStorageSize_ValueChanged);
		resources.ApplyResources(this._nudMaxRecordCount, "_nudMaxRecordCount");
		this._nudMaxRecordCount.Maximum = new decimal(new int[4] { -1, -1, 0, 0 });
		this._nudMaxRecordCount.Name = "_nudMaxRecordCount";
		this._nudMaxRecordCount.ValueChanged += new System.EventHandler(_nudMaxRecordCount_ValueChanged);
		resources.ApplyResources(this._rbStorageSize, "_rbStorageSize");
		this._rbStorageSize.Name = "_rbStorageSize";
		this._rbStorageSize.TabStop = true;
		this.toolTip1.SetToolTip(this._rbStorageSize, resources.GetString("_rbStorageSize.ToolTip"));
		this._rbStorageSize.UseVisualStyleBackColor = true;
		this._rbStorageSize.CheckedChanged += new System.EventHandler(_rbStorageSize_CheckedChanged);
		resources.ApplyResources(this._rbMaxRecordCount, "_rbMaxRecordCount");
		this._rbMaxRecordCount.Name = "_rbMaxRecordCount";
		this._rbMaxRecordCount.TabStop = true;
		this._rbMaxRecordCount.UseVisualStyleBackColor = true;
		this._rbMaxRecordCount.CheckedChanged += new System.EventHandler(_rbMaxRecordCount_CheckedChanged);
		resources.ApplyResources(this._cbCircularBuffer, "_cbCircularBuffer");
		this._cbCircularBuffer.Name = "_cbCircularBuffer";
		this._cbCircularBuffer.UseVisualStyleBackColor = true;
		base.Controls.Add(this._cbCircularBuffer);
		base.Controls.Add(this._gbLimit);
		base.Controls.Add(this._tbSubDirectory);
		base.Controls.Add(this._lbSubdirectory);
		resources.ApplyResources(this, "$this");
		base.Name = "DatabaseFileAlarmStorageObjectEditorView";
		this._gbLimit.ResumeLayout(false);
		this._gbLimit.PerformLayout();
		((System.ComponentModel.ISupportInitialize)this._nudStorageSize).EndInit();
		((System.ComponentModel.ISupportInitialize)this._nudMaxRecordCount).EndInit();
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void _tbSubDirectory_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_databaseFileAlarmStorageObjectEditorViewListener.SubDirectoryChanged(_tbSubDirectory.Text);
		}
	}

	private void _rbNoLimit_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController && _rbNoLimit.Checked)
		{
			_databaseFileAlarmStorageObjectEditorViewListener.LimitChanged((FileLimit)0);
		}
	}

	private void _rbMaxRecordCount_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController && _rbMaxRecordCount.Checked)
		{
			_databaseFileAlarmStorageObjectEditorViewListener.LimitChanged((FileLimit)1);
		}
	}

	private void _rbStorageSize_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController && _rbStorageSize.Checked)
		{
			_databaseFileAlarmStorageObjectEditorViewListener.LimitChanged((FileLimit)2);
		}
	}

	private void _nudMaxRecordCount_ValueChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_databaseFileAlarmStorageObjectEditorViewListener.CountRecordsChanged((ulong)_nudMaxRecordCount.Value);
		}
	}

	private void _nudStorageSize_ValueChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_databaseFileAlarmStorageObjectEditorViewListener.StorageSizeChanged((ulong)_nudStorageSize.Value);
		}
	}

	private void _cmbUnit_SelectedIndexChanged(object sender, EventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFromController)
		{
			StorageSizeUnit unit = (StorageSizeUnit)_cmbUnit.SelectedItem;
			_databaseFileAlarmStorageObjectEditorViewListener.StorageSizeUnitChanged(unit);
		}
	}

	public void SubDirectoryChanged(string stSubDirectory)
	{
		_bFromController = true;
		try
		{
			_tbSubDirectory.Text = stSubDirectory;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetFocus(EditorPosition position)
	{
		switch (position)
		{
		case EditorPosition.SubDirectory:
			_tbSubDirectory.Focus();
			break;
		case EditorPosition.NoLimit:
			_rbNoLimit.Focus();
			break;
		case EditorPosition.CountRecords:
			_rbMaxRecordCount.Focus();
			break;
		case EditorPosition.CountRecordsValue:
			_nudMaxRecordCount.Focus();
			break;
		case EditorPosition.MaximumStorage:
			_rbStorageSize.Focus();
			break;
		case EditorPosition.MaximumStorageValue:
			_nudStorageSize.Focus();
			break;
		case EditorPosition.MaximumStorageUnit:
			_cmbUnit.Focus();
			break;
		case EditorPosition.CircularBuffer:
			_cbCircularBuffer.Focus();
			break;
		}
	}

	public void SetEnabled(EditorPosition position, bool bEnable)
	{
		switch (position)
		{
		case EditorPosition.CountRecordsValue:
			_nudMaxRecordCount.Enabled = bEnable;
			break;
		case EditorPosition.MaximumStorageValue:
			_nudStorageSize.Enabled = bEnable;
			break;
		case EditorPosition.MaximumStorageUnit:
			_cmbUnit.Enabled = bEnable;
			break;
		case EditorPosition.CircularBuffer:
			_cbCircularBuffer.Enabled = bEnable;
			break;
		default:
			Debug.Assert(condition: false, "Unexpected call of SetEnabled for EditorPosition value = " + position);
			break;
		}
	}

	public void LimitChanged(FileLimit limit)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Invalid comparison between Unknown and I4
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Invalid comparison between I4 and Unknown
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Invalid comparison between I4 and Unknown
		_bFromController = true;
		try
		{
			_rbNoLimit.Checked = (int)limit == 0;
			_rbMaxRecordCount.Checked = 1 == (int)limit;
			_rbStorageSize.Checked = 2 == (int)limit;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void CircularBufferChanged(bool bCircularBuffer)
	{
		_bFromController = true;
		try
		{
			_cbCircularBuffer.Checked = bCircularBuffer;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void CountRecordsChanged(ulong ulCountRecords)
	{
		_bFromController = true;
		try
		{
			_nudMaxRecordCount.Value = ulCountRecords;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void StorageSizeChanged(ulong ulSize)
	{
		_bFromController = true;
		try
		{
			_nudStorageSize.Value = ulSize;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void SetStorageSizeUnits(StorageSizeUnit[] units)
	{
		_bFromController = true;
		try
		{
			_cmbUnit.Items.Clear();
			if (units != null)
			{
				for (int i = 0; i < units.Length; i++)
				{
					_cmbUnit.Items.Add(units[i]);
				}
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void StorageSizeUnitChanged(StorageSizeUnit unit)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		_bFromController = true;
		try
		{
			_cmbUnit.SelectedItem = unit;
		}
		finally
		{
			_bFromController = false;
		}
	}
}
