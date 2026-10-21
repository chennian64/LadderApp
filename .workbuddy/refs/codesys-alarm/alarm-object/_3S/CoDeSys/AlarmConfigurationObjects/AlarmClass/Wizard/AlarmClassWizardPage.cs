using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Resources;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Views;

namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard;

public class AlarmClassWizardPage : UserControl, IValidateableControl, IAlarmClassWizardModelListener
{
	private ResourceManager _resourceMgr = new ResourceManager(typeof(Strings));

	private Label _nameLabel;

	private TextBox _nameTextBox;

	private IconComboBox _cmbTemplates;

	private Label _lblCopyFromTemplate;

	private Container components;

	private IAlarmClassWizardViewListener _alarmClassWizardViewListener;

	private bool _bFromController;

	internal Control ObjectNameControl => _nameTextBox;

	internal IAlarmClassTemplateObject AlarmClassTemplate => _alarmClassWizardViewListener.AlarmClassTemplate;

	public AlarmClassWizardPage()
	{
		InitializeComponent();
		_alarmClassWizardViewListener = new AlarmClassWizardController(this);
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
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationObjects.AlarmClass.Wizard.AlarmClassWizardPage));
		this._nameLabel = new System.Windows.Forms.Label();
		this._nameTextBox = new System.Windows.Forms.TextBox();
		this._cmbTemplates = new _3S.CoDeSys.Controls.Controls.IconComboBox();
		this._lblCopyFromTemplate = new System.Windows.Forms.Label();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._nameLabel, "_nameLabel");
		this._nameLabel.Name = "_nameLabel";
		componentResourceManager.ApplyResources(this._nameTextBox, "_nameTextBox");
		this._nameTextBox.Name = "_nameTextBox";
		this._cmbTemplates.DrawMode = System.Windows.Forms.DrawMode.OwnerDrawFixed;
		this._cmbTemplates.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._cmbTemplates.FormattingEnabled = true;
		componentResourceManager.ApplyResources(this._cmbTemplates, "_cmbTemplates");
		this._cmbTemplates.Name = "_cmbTemplates";
		this._cmbTemplates.SelectedIndexChanged += new System.EventHandler(_cmbTemplates_SelectedIndexChanged);
		componentResourceManager.ApplyResources(this._lblCopyFromTemplate, "_lblCopyFromTemplate");
		this._lblCopyFromTemplate.Name = "_lblCopyFromTemplate";
		base.Controls.Add(this._lblCopyFromTemplate);
		base.Controls.Add(this._cmbTemplates);
		base.Controls.Add(this._nameTextBox);
		base.Controls.Add(this._nameLabel);
		componentResourceManager.ApplyResources(this, "$this");
		base.Name = "AlarmClassWizardPage";
		base.VisibleChanged += new System.EventHandler(AlarmClassWizardPage_VisibleChanged);
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	public bool Validate(ref string stMessage, ref Control failedControl)
	{
		return true;
	}

	public void SetAlarmClassTemplateInstances(ICollection<AlarmClassTemplateWrapper> templates)
	{
		_bFromController = true;
		try
		{
			_cmbTemplates.Items.Clear();
			Icon icon = APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.NoAlarmClassTemplateSmall.ico");
			IconComboBoxItem item = new IconComboBoxItem(Strings.NoAlarmClassTemplate_Text, icon, string.Empty);
			_cmbTemplates.Items.Add(item);
			if (templates != null && 0 < templates.Count)
			{
				Icon icon2 = APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.AlarmConfigurationObjects.Resources.AlarmClassTemplateSmall.ico");
				foreach (AlarmClassTemplateWrapper template in templates)
				{
					item = new IconComboBoxItem(template.QualifiedName, icon2, template.Object);
					_cmbTemplates.Items.Add(item);
				}
			}
			else
			{
				_cmbTemplates.Visible = false;
				_lblCopyFromTemplate.Visible = false;
			}
			_cmbTemplates.SelectedIndex = 0;
			_alarmClassWizardViewListener.TemplateChanged(null);
		}
		finally
		{
			_bFromController = false;
		}
	}

	private void _cmbTemplates_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (!_bFromController && _cmbTemplates.SelectedItem is IconComboBoxItem iconComboBoxItem)
		{
			IAlarmClassWizardViewListener alarmClassWizardViewListener = _alarmClassWizardViewListener;
			object tag = iconComboBoxItem.Tag;
			alarmClassWizardViewListener.TemplateChanged((IAlarmClassTemplateObject)((tag is IAlarmClassTemplateObject) ? tag : null));
		}
	}

	private void AlarmClassWizardPage_VisibleChanged(object sender, EventArgs e)
	{
		_alarmClassWizardViewListener.Initialize();
	}
}
