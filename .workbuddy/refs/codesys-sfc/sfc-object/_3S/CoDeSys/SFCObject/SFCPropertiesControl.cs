#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.SFCObject;

public class SFCPropertiesControl : UserControl, IPropertiesEditorView, IEditor
{
	private IEditor _editor;

	private TabControl _tabControl;

	private TabPage _buildOptionsPage;

	private TabPage _flagsPage;

	private FlagsControl _flagsControl;

	private SFCPropertiesFlagsProvider _flagsProvider;

	private SFCPropertyBuildOptionsProvider _buildProvider;

	private CheckBox _useDefaultsCheckBox;

	private BuildControl _buildControl;

	public Control Control => this;

	public Guid ObjectGuid => _editor.ObjectGuid;

	public int ProjectHandle => _editor.ProjectHandle;

	public SFCPropertiesControl()
	{
		InitializeComponent();
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCObject.SFCPropertiesControl));
		this._tabControl = new System.Windows.Forms.TabControl();
		this._flagsPage = new System.Windows.Forms.TabPage();
		this._flagsControl = new _3S.CoDeSys.SFCObject.FlagsControl();
		this._buildOptionsPage = new System.Windows.Forms.TabPage();
		this._buildControl = new _3S.CoDeSys.SFCObject.BuildControl();
		this._useDefaultsCheckBox = new System.Windows.Forms.CheckBox();
		this._tabControl.SuspendLayout();
		this._flagsPage.SuspendLayout();
		this._buildOptionsPage.SuspendLayout();
		base.SuspendLayout();
		this._tabControl.Controls.Add(this._flagsPage);
		this._tabControl.Controls.Add(this._buildOptionsPage);
		componentResourceManager.ApplyResources(this._tabControl, "_tabControl");
		this._tabControl.Name = "_tabControl";
		this._tabControl.SelectedIndex = 0;
		this._flagsPage.Controls.Add(this._flagsControl);
		componentResourceManager.ApplyResources(this._flagsPage, "_flagsPage");
		this._flagsPage.Name = "_flagsPage";
		componentResourceManager.ApplyResources(this._flagsControl, "_flagsControl");
		this._flagsControl.Name = "_flagsControl";
		this._flagsControl.Provider = null;
		this._flagsControl.ReadOnly = false;
		this._buildOptionsPage.Controls.Add(this._buildControl);
		componentResourceManager.ApplyResources(this._buildOptionsPage, "_buildOptionsPage");
		this._buildOptionsPage.Name = "_buildOptionsPage";
		componentResourceManager.ApplyResources(this._buildControl, "_buildControl");
		this._buildControl.Name = "_buildControl";
		this._buildControl.Provider = null;
		componentResourceManager.ApplyResources(this._useDefaultsCheckBox, "_useDefaultsCheckBox");
		this._useDefaultsCheckBox.Name = "_useDefaultsCheckBox";
		this._useDefaultsCheckBox.UseVisualStyleBackColor = true;
		base.Controls.Add(this._useDefaultsCheckBox);
		base.Controls.Add(this._tabControl);
		base.Name = "SFCPropertiesControl";
		componentResourceManager.ApplyResources(this, "$this");
		this._tabControl.ResumeLayout(false);
		this._flagsPage.ResumeLayout(false);
		this._buildOptionsPage.ResumeLayout(false);
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	public void Initialize(IEditor editor)
	{
		if (editor == null)
		{
			throw new ArgumentNullException("editor");
		}
		_editor = editor;
		_buildProvider = new SFCPropertyBuildOptionsProvider((IEditor)(object)this, _buildControl);
		_buildControl.Provider = _buildProvider;
		_flagsProvider = new SFCPropertiesFlagsProvider((IEditor)(object)this, _flagsControl);
		_flagsControl.Provider = _flagsProvider;
		IMetaObject objectToRead = GetObjectToRead();
		Debug.Assert(objectToRead != null);
		if (objectToRead.GetProperty(SFCProperty.Guid) is SFCProperty sFCProperty)
		{
			_useDefaultsCheckBox.Checked = sFCProperty.UseDefaults;
		}
		_useDefaultsCheckBox.CheckedChanged += _useDefaultsCheckBox_CheckedChanged;
	}

	public IMetaObject GetObjectToRead()
	{
		return _editor.GetObjectToRead();
	}

	public void Reload()
	{
		if (_useDefaultsCheckBox.Checked)
		{
			SetReadOnly();
		}
		IMetaObject objectToRead = GetObjectToRead();
		Debug.Assert(objectToRead != null);
		SFCProperty sFCProperty = objectToRead.GetProperty(SFCProperty.Guid) as SFCProperty;
		if (sFCProperty == null)
		{
			sFCProperty = new SFCProperty();
			objectToRead = null;
			try
			{
				objectToRead = GetObjectToModify();
			}
			catch
			{
			}
			if (objectToRead != null)
			{
				objectToRead.AddProperty((IObjectProperty)(object)sFCProperty);
			}
			else
			{
				SetReadOnly();
			}
		}
		_flagsProvider.Reload(sFCProperty);
		_flagsControl.AdjustColumnWidths(bAll: true);
		_buildProvider.Reload(sFCProperty);
	}

	public void SetObject(int nProjectHandle, Guid objectGuid)
	{
	}

	public void Save(bool bCommit)
	{
		if (bCommit)
		{
			string stMessage = null;
			Control failedControl = null;
			if (_buildControl.GetError(ref stMessage, ref failedControl))
			{
				throw new Exception(stMessage);
			}
		}
	}

	public IMetaObject GetObjectToModify()
	{
		return _editor.GetObjectToModify();
	}

	private void SetReadOnly()
	{
		_buildOptionsPage.Enabled = false;
		_flagsPage.Enabled = false;
		_flagsControl.ReadOnly = true;
	}

	private void _useDefaultsCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		IMetaObject objectToModify = GetObjectToModify();
		if (objectToModify != null)
		{
			SFCProperty obj = objectToModify.GetProperty(SFCProperty.Guid) as SFCProperty;
			Debug.Assert(obj != null);
			obj.UseDefaults = _useDefaultsCheckBox.Checked;
			if (_useDefaultsCheckBox.Checked)
			{
				_buildOptionsPage.Enabled = false;
				_flagsPage.Enabled = false;
				_flagsControl.ReadOnly = true;
			}
			else
			{
				_buildOptionsPage.Enabled = true;
				_flagsPage.Enabled = true;
				_flagsControl.ReadOnly = false;
			}
			_buildProvider.Invalidate();
			_flagsProvider.Invalidate();
		}
	}
}
