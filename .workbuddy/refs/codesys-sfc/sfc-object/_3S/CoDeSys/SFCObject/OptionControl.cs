#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Windows.Forms;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.SFCObject;

[AssociatedOnlineHelpTopic("core.SFCObject.Options.chm::/_cds_dlg_options_as_editor.htm")]
[AssociatedOnlineHelpTopic("core.SFCObject.Options.chm::/core_sfcobject_options_home.htm")]
public class OptionControl : UserControl
{
	private TabControl tabControl;

	private TabPage _flagsTabPage;

	private FlagsControl _flagsControl;

	private OptionsFlagsProvider _flagsProvider = new OptionsFlagsProvider();

	private OptionsBuildOptionsProvider _buildProvider = new OptionsBuildOptionsProvider();

	private TabPage _buildTabPage;

	private BuildControl _buildControl;

	private Button _applyToAllButton;

	private Container components;

	public OptionControl()
	{
		InitializeComponent();
		_flagsControl.Provider = _flagsProvider;
		_flagsControl.Reload();
		_buildControl.Provider = _buildProvider;
		_buildControl.Reload();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_flagsControl.AdjustColumnWidths(bAll: true);
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCObject.OptionControl));
		this.tabControl = new System.Windows.Forms.TabControl();
		this._flagsTabPage = new System.Windows.Forms.TabPage();
		this._flagsControl = new _3S.CoDeSys.SFCObject.FlagsControl();
		this._buildTabPage = new System.Windows.Forms.TabPage();
		this._buildControl = new _3S.CoDeSys.SFCObject.BuildControl();
		this._applyToAllButton = new System.Windows.Forms.Button();
		this.tabControl.SuspendLayout();
		this._flagsTabPage.SuspendLayout();
		this._buildTabPage.SuspendLayout();
		base.SuspendLayout();
		this.tabControl.Controls.Add(this._flagsTabPage);
		this.tabControl.Controls.Add(this._buildTabPage);
		componentResourceManager.ApplyResources(this.tabControl, "tabControl");
		this.tabControl.Name = "tabControl";
		this.tabControl.SelectedIndex = 0;
		this._flagsTabPage.Controls.Add(this._flagsControl);
		componentResourceManager.ApplyResources(this._flagsTabPage, "_flagsTabPage");
		this._flagsTabPage.Name = "_flagsTabPage";
		componentResourceManager.ApplyResources(this._flagsControl, "_flagsControl");
		this._flagsControl.Name = "_flagsControl";
		this._flagsControl.Provider = null;
		this._flagsControl.ReadOnly = false;
		this._buildTabPage.Controls.Add(this._buildControl);
		componentResourceManager.ApplyResources(this._buildTabPage, "_buildTabPage");
		this._buildTabPage.Name = "_buildTabPage";
		componentResourceManager.ApplyResources(this._buildControl, "_buildControl");
		this._buildControl.Name = "_buildControl";
		this._buildControl.Provider = null;
		componentResourceManager.ApplyResources(this._applyToAllButton, "_applyToAllButton");
		this._applyToAllButton.Name = "_applyToAllButton";
		this._applyToAllButton.UseVisualStyleBackColor = true;
		this._applyToAllButton.Click += new System.EventHandler(_applyToAllButton_Click);
		base.Controls.Add(this._applyToAllButton);
		base.Controls.Add(this.tabControl);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "OptionControl";
		this.tabControl.ResumeLayout(false);
		this._flagsTabPage.ResumeLayout(false);
		this._buildTabPage.ResumeLayout(false);
		base.ResumeLayout(false);
	}

	public bool ValidateAndFlush(ref string stMessage, ref Control failedControl)
	{
		if (_buildControl.GetError(ref stMessage, ref failedControl))
		{
			return false;
		}
		_buildProvider.Flush();
		_flagsProvider.Flush();
		return true;
	}

	public bool Save(ref string stMessage, ref Control failedControl)
	{
		if (ValidateAndFlush(ref stMessage, ref failedControl))
		{
			if (((IEngine)APEnvironment.Engine).Projects.PrimaryProject != null)
			{
				int handle = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
				Guid[] allObjects = APEnvironment.ObjectMgr.GetAllObjects(handle);
				foreach (Guid guid in allObjects)
				{
					if (!APEnvironment.ObjectMgr.ExistsObject(handle, guid))
					{
						continue;
					}
					IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(handle, guid);
					if ((!typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType) || metaObjectStub.EmbeddedObjectTypes == null || metaObjectStub.EmbeddedObjectTypes.Length != 1 || !typeof(ISFCImplementationObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[0])) && (!typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType) || metaObjectStub.EmbeddedObjectTypes == null || metaObjectStub.EmbeddedObjectTypes.Length != 2 || !typeof(IVarDeclObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[0]) || !typeof(ISFCImplementationObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[1])))
					{
						continue;
					}
					IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
					if (objectToRead != null)
					{
						SFCProperty obj = objectToRead.GetProperty(SFCProperty.Guid) as SFCProperty;
						Debug.Assert(obj != null);
						if (obj.UseDefaults)
						{
							IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
							APEnvironment.ObjectMgr.SetObject(objectToModify, true, (object)null);
						}
					}
				}
			}
			return true;
		}
		return false;
	}

	private void _applyToAllButton_Click(object sender, EventArgs e)
	{
		string stMessage = null;
		Control failedControl = null;
		if (ValidateAndFlush(ref stMessage, ref failedControl))
		{
			ApplyToAllSFCObjects();
		}
	}

	public void ApplyToAllSFCObjects()
	{
		if (((IEngine)APEnvironment.Engine).Projects.PrimaryProject == null)
		{
			return;
		}
		int handle = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
		Guid[] allObjects = APEnvironment.ObjectMgr.GetAllObjects(handle);
		foreach (Guid guid in allObjects)
		{
			if (!APEnvironment.ObjectMgr.ExistsObject(handle, guid))
			{
				continue;
			}
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(handle, guid);
			if ((!typeof(IActionObject).IsAssignableFrom(metaObjectStub.ObjectType) || metaObjectStub.EmbeddedObjectTypes == null || metaObjectStub.EmbeddedObjectTypes.Length != 1 || !typeof(ISFCImplementationObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[0])) && (!typeof(IPOUObject).IsAssignableFrom(metaObjectStub.ObjectType) || metaObjectStub.EmbeddedObjectTypes == null || metaObjectStub.EmbeddedObjectTypes.Length != 2 || !typeof(IVarDeclObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[0]) || !typeof(ISFCImplementationObject).IsAssignableFrom(metaObjectStub.EmbeddedObjectTypes[1])))
			{
				continue;
			}
			IMetaObject objectToModify = APEnvironment.ObjectMgr.GetObjectToModify(metaObjectStub.ProjectHandle, metaObjectStub.ObjectGuid);
			if (objectToModify != null)
			{
				SFCProperty sFCProperty = objectToModify.GetProperty(SFCProperty.Guid) as SFCProperty;
				if (sFCProperty == null)
				{
					sFCProperty = new SFCProperty();
					sFCProperty.SetToCurrentDefaults();
					objectToModify.AddProperty((IObjectProperty)(object)sFCProperty);
				}
				sFCProperty.UseDefaults = true;
				APEnvironment.ObjectMgr.SetObject(objectToModify, true, (object)null);
			}
		}
	}
}
