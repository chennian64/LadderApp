#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_obj_alarm_storage.htm")]
internal sealed class AlarmStorageExportConfigDialog : Form, IAlarmStorageExportConfigModelListener
{
	private IAlarmStorageExportConfigViewListener _alarmStorageExportConfigViewListener;

	private bool _bFromController;

	private Label _lblExportFile;

	private TextBox _tbExportFile;

	private Button _btCancel;

	private Button _btSelectExportFile;

	private TabControl _tabControl;

	private TabPage _tabPageBasicSettings;

	private ComboBox _cmbLanguage;

	private Label _lblLanguage;

	private GroupBox _gbFilter;

	private Label _lblTimestampTo;

	private Label _lblTimestampFrom;

	private RadioButton _rbExportTimestampRange;

	private RadioButton _rbExportAll;

	private TabPage _tabPageAdvancedSettings;

	private GroupBox _gbFileFormat;

	private RadioButton _rbRaw;

	private RadioButton _rbFormatted;

	private GroupBox _gbSorting;

	private RadioButton _rbAscending;

	private RadioButton _rbDescending;

	private GroupBox _gbFormattingOptions;

	private TextBox _tbTimeFormat;

	private Label _lblTimeFormat;

	private TextBox _tbDateFormat;

	private Label _lblDateFormat;

	private TextBox _tbNumberFormat;

	private Label _lblNumberFormat;

	private DateTimePicker _dtpTo;

	private DateTimePicker _dtpFrom;

	private ErrorProvider _errorProvider;

	private IContainer components;

	private GroupBox _gbSeparator;

	private RadioButton _rbTab;

	private RadioButton _rbComma;

	private RadioButton _rbSemicolon;

	private CheckBox _cbLocalTime;

	private Button _btOK;

	internal AlarmStorageExportConfigModel Model => _alarmStorageExportConfigViewListener.Model;

	public AlarmStorageExportConfigDialog(IOnlineDevice onlineDevice, IMetaObjectStub mosAppl)
	{
		InitializeComponent();
		string customFormat = CultureInfo.CurrentCulture.DateTimeFormat.LongDatePattern + " " + CultureInfo.CurrentCulture.DateTimeFormat.ShortTimePattern;
		_dtpFrom.Format = DateTimePickerFormat.Custom;
		_dtpFrom.CustomFormat = customFormat;
		_dtpTo.Format = DateTimePickerFormat.Custom;
		_dtpTo.CustomFormat = customFormat;
		AlarmStorageExportConfigController alarmStorageExportConfigViewListener = new AlarmStorageExportConfigController(this, onlineDevice, mosAppl);
		_alarmStorageExportConfigViewListener = alarmStorageExportConfigViewListener;
		_alarmStorageExportConfigViewListener.Initialize();
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export.AlarmStorageExportConfigDialog));
		this._lblExportFile = new System.Windows.Forms.Label();
		this._tbExportFile = new System.Windows.Forms.TextBox();
		this._btCancel = new System.Windows.Forms.Button();
		this._btOK = new System.Windows.Forms.Button();
		this._btSelectExportFile = new System.Windows.Forms.Button();
		this._tabControl = new System.Windows.Forms.TabControl();
		this._tabPageBasicSettings = new System.Windows.Forms.TabPage();
		this._cmbLanguage = new System.Windows.Forms.ComboBox();
		this._lblLanguage = new System.Windows.Forms.Label();
		this._gbFilter = new System.Windows.Forms.GroupBox();
		this._dtpTo = new System.Windows.Forms.DateTimePicker();
		this._dtpFrom = new System.Windows.Forms.DateTimePicker();
		this._lblTimestampTo = new System.Windows.Forms.Label();
		this._lblTimestampFrom = new System.Windows.Forms.Label();
		this._rbExportTimestampRange = new System.Windows.Forms.RadioButton();
		this._rbExportAll = new System.Windows.Forms.RadioButton();
		this._tabPageAdvancedSettings = new System.Windows.Forms.TabPage();
		this._cbLocalTime = new System.Windows.Forms.CheckBox();
		this._gbSeparator = new System.Windows.Forms.GroupBox();
		this._rbTab = new System.Windows.Forms.RadioButton();
		this._rbComma = new System.Windows.Forms.RadioButton();
		this._rbSemicolon = new System.Windows.Forms.RadioButton();
		this._gbFormattingOptions = new System.Windows.Forms.GroupBox();
		this._tbTimeFormat = new System.Windows.Forms.TextBox();
		this._lblTimeFormat = new System.Windows.Forms.Label();
		this._tbDateFormat = new System.Windows.Forms.TextBox();
		this._lblDateFormat = new System.Windows.Forms.Label();
		this._tbNumberFormat = new System.Windows.Forms.TextBox();
		this._lblNumberFormat = new System.Windows.Forms.Label();
		this._gbFileFormat = new System.Windows.Forms.GroupBox();
		this._rbRaw = new System.Windows.Forms.RadioButton();
		this._rbFormatted = new System.Windows.Forms.RadioButton();
		this._gbSorting = new System.Windows.Forms.GroupBox();
		this._rbAscending = new System.Windows.Forms.RadioButton();
		this._rbDescending = new System.Windows.Forms.RadioButton();
		this._errorProvider = new System.Windows.Forms.ErrorProvider(this.components);
		this._tabControl.SuspendLayout();
		this._tabPageBasicSettings.SuspendLayout();
		this._gbFilter.SuspendLayout();
		this._tabPageAdvancedSettings.SuspendLayout();
		this._gbSeparator.SuspendLayout();
		this._gbFormattingOptions.SuspendLayout();
		this._gbFileFormat.SuspendLayout();
		this._gbSorting.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._errorProvider).BeginInit();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._lblExportFile, "_lblExportFile");
		this._lblExportFile.Name = "_lblExportFile";
		componentResourceManager.ApplyResources(this._tbExportFile, "_tbExportFile");
		this._tbExportFile.Name = "_tbExportFile";
		this._tbExportFile.TextChanged += new System.EventHandler(_tbExportFile_TextChanged);
		componentResourceManager.ApplyResources(this._btCancel, "_btCancel");
		this._btCancel.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		this._btCancel.Name = "_btCancel";
		componentResourceManager.ApplyResources(this._btOK, "_btOK");
		this._btOK.Name = "_btOK";
		this._btOK.Click += new System.EventHandler(_btOK_Click);
		componentResourceManager.ApplyResources(this._btSelectExportFile, "_btSelectExportFile");
		this._btSelectExportFile.Name = "_btSelectExportFile";
		this._btSelectExportFile.UseVisualStyleBackColor = true;
		this._btSelectExportFile.Click += new System.EventHandler(_btSelectExportFile_Click);
		componentResourceManager.ApplyResources(this._tabControl, "_tabControl");
		this._tabControl.Controls.Add(this._tabPageBasicSettings);
		this._tabControl.Controls.Add(this._tabPageAdvancedSettings);
		this._tabControl.Name = "_tabControl";
		this._tabControl.SelectedIndex = 0;
		this._tabPageBasicSettings.Controls.Add(this._cmbLanguage);
		this._tabPageBasicSettings.Controls.Add(this._lblLanguage);
		this._tabPageBasicSettings.Controls.Add(this._gbFilter);
		componentResourceManager.ApplyResources(this._tabPageBasicSettings, "_tabPageBasicSettings");
		this._tabPageBasicSettings.Name = "_tabPageBasicSettings";
		this._tabPageBasicSettings.UseVisualStyleBackColor = true;
		this._cmbLanguage.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbLanguage.FormattingEnabled = true;
		componentResourceManager.ApplyResources(this._cmbLanguage, "_cmbLanguage");
		this._cmbLanguage.Name = "_cmbLanguage";
		this._cmbLanguage.SelectedIndexChanged += new System.EventHandler(_cmbLanguage_SelectedIndexChanged);
		componentResourceManager.ApplyResources(this._lblLanguage, "_lblLanguage");
		this._lblLanguage.Name = "_lblLanguage";
		componentResourceManager.ApplyResources(this._gbFilter, "_gbFilter");
		this._gbFilter.Controls.Add(this._dtpTo);
		this._gbFilter.Controls.Add(this._dtpFrom);
		this._gbFilter.Controls.Add(this._lblTimestampTo);
		this._gbFilter.Controls.Add(this._lblTimestampFrom);
		this._gbFilter.Controls.Add(this._rbExportTimestampRange);
		this._gbFilter.Controls.Add(this._rbExportAll);
		this._gbFilter.Name = "_gbFilter";
		this._gbFilter.TabStop = false;
		componentResourceManager.ApplyResources(this._dtpTo, "_dtpTo");
		this._dtpTo.Name = "_dtpTo";
		this._dtpTo.ValueChanged += new System.EventHandler(_dtpTo_ValueChanged);
		componentResourceManager.ApplyResources(this._dtpFrom, "_dtpFrom");
		this._dtpFrom.Name = "_dtpFrom";
		this._dtpFrom.ValueChanged += new System.EventHandler(_dtpFrom_ValueChanged);
		componentResourceManager.ApplyResources(this._lblTimestampTo, "_lblTimestampTo");
		this._lblTimestampTo.Name = "_lblTimestampTo";
		componentResourceManager.ApplyResources(this._lblTimestampFrom, "_lblTimestampFrom");
		this._lblTimestampFrom.Name = "_lblTimestampFrom";
		componentResourceManager.ApplyResources(this._rbExportTimestampRange, "_rbExportTimestampRange");
		this._rbExportTimestampRange.Name = "_rbExportTimestampRange";
		this._rbExportTimestampRange.TabStop = true;
		this._rbExportTimestampRange.UseVisualStyleBackColor = true;
		this._rbExportTimestampRange.CheckedChanged += new System.EventHandler(_rbExportTimestampRange_CheckedChanged);
		componentResourceManager.ApplyResources(this._rbExportAll, "_rbExportAll");
		this._rbExportAll.Name = "_rbExportAll";
		this._rbExportAll.TabStop = true;
		this._rbExportAll.UseVisualStyleBackColor = true;
		this._rbExportAll.CheckedChanged += new System.EventHandler(_rbExportAll_CheckedChanged);
		this._tabPageAdvancedSettings.Controls.Add(this._cbLocalTime);
		this._tabPageAdvancedSettings.Controls.Add(this._gbSeparator);
		this._tabPageAdvancedSettings.Controls.Add(this._gbFormattingOptions);
		this._tabPageAdvancedSettings.Controls.Add(this._gbFileFormat);
		this._tabPageAdvancedSettings.Controls.Add(this._gbSorting);
		componentResourceManager.ApplyResources(this._tabPageAdvancedSettings, "_tabPageAdvancedSettings");
		this._tabPageAdvancedSettings.Name = "_tabPageAdvancedSettings";
		this._tabPageAdvancedSettings.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this._cbLocalTime, "_cbLocalTime");
		this._cbLocalTime.Name = "_cbLocalTime";
		this._cbLocalTime.UseVisualStyleBackColor = true;
		this._cbLocalTime.CheckedChanged += new System.EventHandler(_cbLocalTime_CheckedChanged);
		componentResourceManager.ApplyResources(this._gbSeparator, "_gbSeparator");
		this._gbSeparator.Controls.Add(this._rbTab);
		this._gbSeparator.Controls.Add(this._rbComma);
		this._gbSeparator.Controls.Add(this._rbSemicolon);
		this._gbSeparator.Name = "_gbSeparator";
		this._gbSeparator.TabStop = false;
		componentResourceManager.ApplyResources(this._rbTab, "_rbTab");
		this._rbTab.Name = "_rbTab";
		this._rbTab.TabStop = true;
		this._rbTab.UseVisualStyleBackColor = true;
		this._rbTab.CheckedChanged += new System.EventHandler(_rbTab_CheckedChanged);
		componentResourceManager.ApplyResources(this._rbComma, "_rbComma");
		this._rbComma.Name = "_rbComma";
		this._rbComma.TabStop = true;
		this._rbComma.UseVisualStyleBackColor = true;
		this._rbComma.CheckedChanged += new System.EventHandler(_rbComma_CheckedChanged);
		componentResourceManager.ApplyResources(this._rbSemicolon, "_rbSemicolon");
		this._rbSemicolon.Name = "_rbSemicolon";
		this._rbSemicolon.TabStop = true;
		this._rbSemicolon.UseVisualStyleBackColor = true;
		this._rbSemicolon.CheckedChanged += new System.EventHandler(_rbSemicolon_CheckedChanged);
		this._gbFormattingOptions.Controls.Add(this._tbTimeFormat);
		this._gbFormattingOptions.Controls.Add(this._lblTimeFormat);
		this._gbFormattingOptions.Controls.Add(this._tbDateFormat);
		this._gbFormattingOptions.Controls.Add(this._lblDateFormat);
		this._gbFormattingOptions.Controls.Add(this._tbNumberFormat);
		this._gbFormattingOptions.Controls.Add(this._lblNumberFormat);
		componentResourceManager.ApplyResources(this._gbFormattingOptions, "_gbFormattingOptions");
		this._gbFormattingOptions.Name = "_gbFormattingOptions";
		this._gbFormattingOptions.TabStop = false;
		componentResourceManager.ApplyResources(this._tbTimeFormat, "_tbTimeFormat");
		this._tbTimeFormat.Name = "_tbTimeFormat";
		this._tbTimeFormat.TextChanged += new System.EventHandler(_tbTimeFormat_TextChanged);
		componentResourceManager.ApplyResources(this._lblTimeFormat, "_lblTimeFormat");
		this._lblTimeFormat.Name = "_lblTimeFormat";
		componentResourceManager.ApplyResources(this._tbDateFormat, "_tbDateFormat");
		this._tbDateFormat.Name = "_tbDateFormat";
		this._tbDateFormat.TextChanged += new System.EventHandler(_tbDateFormat_TextChanged);
		componentResourceManager.ApplyResources(this._lblDateFormat, "_lblDateFormat");
		this._lblDateFormat.Name = "_lblDateFormat";
		componentResourceManager.ApplyResources(this._tbNumberFormat, "_tbNumberFormat");
		this._tbNumberFormat.Name = "_tbNumberFormat";
		this._tbNumberFormat.TextChanged += new System.EventHandler(_tbNumberFormat_TextChanged);
		componentResourceManager.ApplyResources(this._lblNumberFormat, "_lblNumberFormat");
		this._lblNumberFormat.Name = "_lblNumberFormat";
		componentResourceManager.ApplyResources(this._gbFileFormat, "_gbFileFormat");
		this._gbFileFormat.Controls.Add(this._rbRaw);
		this._gbFileFormat.Controls.Add(this._rbFormatted);
		this._gbFileFormat.Name = "_gbFileFormat";
		this._gbFileFormat.TabStop = false;
		componentResourceManager.ApplyResources(this._rbRaw, "_rbRaw");
		this._rbRaw.Name = "_rbRaw";
		this._rbRaw.TabStop = true;
		this._rbRaw.UseVisualStyleBackColor = true;
		this._rbRaw.CheckedChanged += new System.EventHandler(_rbRaw_CheckedChanged);
		componentResourceManager.ApplyResources(this._rbFormatted, "_rbFormatted");
		this._rbFormatted.Name = "_rbFormatted";
		this._rbFormatted.TabStop = true;
		this._rbFormatted.UseVisualStyleBackColor = true;
		this._rbFormatted.CheckedChanged += new System.EventHandler(_rbFormatted_CheckedChanged);
		this._gbSorting.Controls.Add(this._rbAscending);
		this._gbSorting.Controls.Add(this._rbDescending);
		componentResourceManager.ApplyResources(this._gbSorting, "_gbSorting");
		this._gbSorting.Name = "_gbSorting";
		this._gbSorting.TabStop = false;
		componentResourceManager.ApplyResources(this._rbAscending, "_rbAscending");
		this._rbAscending.Name = "_rbAscending";
		this._rbAscending.TabStop = true;
		this._rbAscending.UseVisualStyleBackColor = true;
		this._rbAscending.CheckedChanged += new System.EventHandler(_rbAscending_CheckedChanged);
		componentResourceManager.ApplyResources(this._rbDescending, "_rbDescending");
		this._rbDescending.Name = "_rbDescending";
		this._rbDescending.TabStop = true;
		this._rbDescending.UseVisualStyleBackColor = true;
		this._rbDescending.CheckedChanged += new System.EventHandler(_rbDescending_CheckedChanged);
		this._errorProvider.ContainerControl = this;
		base.AcceptButton = this._btOK;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._btCancel;
		base.Controls.Add(this._tabControl);
		base.Controls.Add(this._btSelectExportFile);
		base.Controls.Add(this._btCancel);
		base.Controls.Add(this._btOK);
		base.Controls.Add(this._tbExportFile);
		base.Controls.Add(this._lblExportFile);
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "AlarmStorageExportConfigDialog";
		base.ShowInTaskbar = false;
		this._tabControl.ResumeLayout(false);
		this._tabPageBasicSettings.ResumeLayout(false);
		this._tabPageBasicSettings.PerformLayout();
		this._gbFilter.ResumeLayout(false);
		this._gbFilter.PerformLayout();
		this._tabPageAdvancedSettings.ResumeLayout(false);
		this._tabPageAdvancedSettings.PerformLayout();
		this._gbSeparator.ResumeLayout(false);
		this._gbSeparator.PerformLayout();
		this._gbFormattingOptions.ResumeLayout(false);
		this._gbFormattingOptions.PerformLayout();
		this._gbFileFormat.ResumeLayout(false);
		this._gbFileFormat.PerformLayout();
		this._gbSorting.ResumeLayout(false);
		this._gbSorting.PerformLayout();
		((System.ComponentModel.ISupportInitialize)this._errorProvider).EndInit();
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	private void SetMinMaxTimestampRange(DateTimePicker dateTimePicker, DateTime dtMinTimestamp, DateTime dtMaxTimestamp)
	{
		dateTimePicker.MinDate = dtMinTimestamp;
		dateTimePicker.MaxDate = dtMaxTimestamp;
	}

	public void SetEnabled(EditorPosition position, bool bEnable)
	{
		switch (position)
		{
		case EditorPosition.Ok:
			_btOK.Enabled = bEnable;
			break;
		case EditorPosition.TimestampFrom:
			_dtpFrom.Enabled = bEnable;
			_lblTimestampFrom.Enabled = bEnable;
			break;
		case EditorPosition.TimestampTo:
			_dtpTo.Enabled = bEnable;
			_lblTimestampTo.Enabled = bEnable;
			break;
		case EditorPosition.Language:
			_cmbLanguage.Enabled = bEnable;
			_lblLanguage.Enabled = bEnable;
			break;
		case EditorPosition.RealFormat:
			_tbNumberFormat.Enabled = bEnable;
			_lblNumberFormat.Enabled = bEnable;
			break;
		case EditorPosition.DateFormat:
			_tbDateFormat.Enabled = bEnable;
			_lblDateFormat.Enabled = bEnable;
			break;
		case EditorPosition.TimeFormat:
			_tbTimeFormat.Enabled = bEnable;
			_lblTimeFormat.Enabled = bEnable;
			break;
		case EditorPosition.FormattingOptions:
			_gbFormattingOptions.Enabled = bEnable;
			break;
		case EditorPosition.LocalTime:
			_cbLocalTime.Enabled = bEnable;
			break;
		default:
			Debug.Assert(condition: false, "Unexpected call of SetEnabled for EditorPosition value = " + position);
			break;
		}
	}

	public void ShowError(EditorPosition editorPosition, string stErrorMsg)
	{
		switch (editorPosition)
		{
		case EditorPosition.ExportFile:
			_errorProvider.SetError(_tbExportFile, stErrorMsg);
			_errorProvider.SetIconAlignment(_tbExportFile, ErrorIconAlignment.MiddleLeft);
			break;
		case EditorPosition.ExportRange:
			_errorProvider.SetError(_rbExportAll, stErrorMsg);
			_errorProvider.SetIconAlignment(_rbExportAll, ErrorIconAlignment.MiddleRight);
			break;
		case EditorPosition.TimestampFrom:
			_errorProvider.SetError(_dtpFrom, stErrorMsg);
			_errorProvider.SetIconAlignment(_dtpFrom, ErrorIconAlignment.MiddleRight);
			break;
		case EditorPosition.RealFormat:
			_errorProvider.SetError(_tbNumberFormat, stErrorMsg);
			_errorProvider.SetIconAlignment(_tbNumberFormat, ErrorIconAlignment.MiddleRight);
			break;
		case EditorPosition.DateFormat:
			_errorProvider.SetError(_tbDateFormat, stErrorMsg);
			_errorProvider.SetIconAlignment(_tbDateFormat, ErrorIconAlignment.MiddleRight);
			break;
		case EditorPosition.TimeFormat:
			_errorProvider.SetError(_tbTimeFormat, stErrorMsg);
			_errorProvider.SetIconAlignment(_tbTimeFormat, ErrorIconAlignment.MiddleRight);
			break;
		case EditorPosition.Ok:
			_errorProvider.SetError(_btOK, stErrorMsg);
			_errorProvider.SetIconAlignment(_btOK, ErrorIconAlignment.MiddleLeft);
			break;
		case EditorPosition.TimestampTo:
		case EditorPosition.Language:
			break;
		}
	}

	public void ShowExportFile(string stExportFile)
	{
		_bFromController = true;
		try
		{
			_tbExportFile.Text = stExportFile;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowMinMaxTimestampRange(long lMinTimestamp, long lMaxTimestamp, long lFromTimestamp, long lToTimestamp)
	{
		_bFromController = true;
		try
		{
			lMinTimestamp = TimestampToLocal(lMinTimestamp);
			lMaxTimestamp = TimestampToLocal(lMaxTimestamp);
			lFromTimestamp = TimestampToLocal(lFromTimestamp);
			lToTimestamp = TimestampToLocal(lToTimestamp);
			DateTime dtMinTimestamp = Utils.ConvertToDateTime(lMinTimestamp);
			DateTime dtMaxTimestamp = Utils.ConvertToDateTime(lMaxTimestamp);
			DateTime value = Utils.ConvertToDateTime(lFromTimestamp);
			DateTime value2 = Utils.ConvertToDateTime(lToTimestamp);
			_dtpFrom.Value = value;
			_dtpTo.Value = value2;
			SetMinMaxTimestampRange(_dtpFrom, dtMinTimestamp, dtMaxTimestamp);
			SetMinMaxTimestampRange(_dtpTo, dtMinTimestamp, dtMaxTimestamp);
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowSeparator(string stSeparator)
	{
		_bFromController = true;
		try
		{
			_rbComma.Checked = "," == stSeparator;
			_rbSemicolon.Checked = ";" == stSeparator;
			_rbTab.Checked = "\t" == stSeparator;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowExportAll(bool bExportAll)
	{
		_bFromController = true;
		try
		{
			_rbExportAll.Checked = bExportAll;
			_rbExportTimestampRange.Checked = !bExportAll;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowSortAscending(bool bSortAscending)
	{
		_bFromController = true;
		try
		{
			_rbAscending.Checked = bSortAscending;
			_rbDescending.Checked = !bSortAscending;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowLanguages(string[] stLanguages)
	{
		_bFromController = true;
		try
		{
			_cmbLanguage.Items.Clear();
			if (stLanguages == null)
			{
				return;
			}
			for (int i = 0; i < stLanguages.Length; i++)
			{
				if (string.IsNullOrEmpty(stLanguages[i]))
				{
					_cmbLanguage.Items.Add(Strings.AlarmStorageExportDefaultLanguage_Text);
					_cmbLanguage.Tag = i;
				}
				else
				{
					_cmbLanguage.Items.Add(stLanguages[i]);
				}
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowLanguage(string stLanguage)
	{
		_bFromController = true;
		try
		{
			if (string.IsNullOrEmpty(stLanguage))
			{
				if (_cmbLanguage.Tag != null && _cmbLanguage.Tag is int)
				{
					int selectedIndex = (int)_cmbLanguage.Tag;
					_cmbLanguage.SelectedIndex = selectedIndex;
				}
			}
			else
			{
				_cmbLanguage.SelectedItem = stLanguage;
			}
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowFormattedOutput(bool bFormattedOutput)
	{
		_bFromController = true;
		try
		{
			_rbFormatted.Checked = bFormattedOutput;
			_rbRaw.Checked = !bFormattedOutput;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowRealFormat(string stRealFormat)
	{
		_bFromController = true;
		try
		{
			_tbNumberFormat.Text = stRealFormat;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowDateFormat(string stDateFormat)
	{
		_bFromController = true;
		try
		{
			_tbDateFormat.Text = stDateFormat;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowTimeFormat(string stTimeFormat)
	{
		_bFromController = true;
		try
		{
			_tbTimeFormat.Text = stTimeFormat;
		}
		finally
		{
			_bFromController = false;
		}
	}

	public void ShowLocalTime(bool bLocalTime)
	{
		_bFromController = true;
		try
		{
			_cbLocalTime.Checked = bLocalTime;
		}
		finally
		{
			_bFromController = false;
		}
	}

	private void _tbExportFile_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.ExportFileChanged(_tbExportFile.Text);
		}
	}

	private void _btSelectExportFile_Click(object sender, EventArgs e)
	{
		_alarmStorageExportConfigViewListener.SelectExportFile();
	}

	private void _dtpFrom_ValueChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			long lTimestamp = Utils.ConvertFromDateTime(_dtpFrom.Value);
			lTimestamp = TimestampToUTC(lTimestamp);
			_alarmStorageExportConfigViewListener.TimestampFromChanged(lTimestamp);
		}
	}

	private void _dtpTo_ValueChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			long lTimestamp = Utils.ConvertFromDateTime(_dtpTo.Value);
			lTimestamp = TimestampToUTC(lTimestamp);
			_alarmStorageExportConfigViewListener.TimestampToChanged(lTimestamp);
		}
	}

	private void _rbExportAll_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.ExportAllChanged(_rbExportAll.Checked);
		}
	}

	private void _rbExportTimestampRange_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.ExportAllChanged(!_rbExportTimestampRange.Checked);
		}
	}

	private void _rbAscending_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.SortAscendingChanged(_rbAscending.Checked);
		}
	}

	private void _rbDescending_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.SortAscendingChanged(!_rbDescending.Checked);
		}
	}

	private void _rbFormatted_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.FormattedOutputChanged(_rbFormatted.Checked);
		}
	}

	private void _rbRaw_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.FormattedOutputChanged(!_rbRaw.Checked);
		}
	}

	private void _cmbLanguage_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			int num = -1;
			if (_cmbLanguage.Tag != null && _cmbLanguage.Tag is int)
			{
				num = (int)_cmbLanguage.Tag;
			}
			string stLanguage = string.Empty;
			if (_cmbLanguage.SelectedIndex != num)
			{
				stLanguage = _cmbLanguage.SelectedItem as string;
			}
			_alarmStorageExportConfigViewListener.LanguageChanged(stLanguage);
		}
	}

	private void _tbNumberFormat_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.RealFormatChanged(_tbNumberFormat.Text);
		}
	}

	private void _tbDateFormat_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.DateFormatChanged(_tbDateFormat.Text);
		}
	}

	private void _tbTimeFormat_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.TimeFormatChanged(_tbTimeFormat.Text);
		}
	}

	private void _btOK_Click(object sender, EventArgs e)
	{
		if (_alarmStorageExportConfigViewListener.OkClicked())
		{
			base.DialogResult = DialogResult.OK;
			Close();
		}
	}

	private void _rbSemicolon_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.SeparatorChanged(";");
		}
	}

	private void _rbComma_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.SeparatorChanged(",");
		}
	}

	private void _rbTab_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.SeparatorChanged("\t");
		}
	}

	private void _cbLocalTime_CheckedChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmStorageExportConfigViewListener.LocalTimeChanged(_cbLocalTime.Checked);
		}
	}

	private static long TimestampToLocal(long lTimestamp)
	{
		return new DateTime(lTimestamp, DateTimeKind.Utc).ToLocalTime().Ticks;
	}

	private static long TimestampToUTC(long lTimestamp)
	{
		return new DateTime(lTimestamp, DateTimeKind.Local).ToUniversalTime().Ticks;
	}
}
