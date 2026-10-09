using System;
using System.ComponentModel;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.SFCEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_obj_action.htm")]
[AssociatedOnlineHelpTopic("core.frame.overview.chm::/Object_Action.htm")]
public class EmbeddedActionWizard : UserControl, IValidateableControl
{
	private ComboBox _languageComboBox;

	private Label _languageLabel;

	private Container components;

	internal IImplementationObjectFactory ImplementationObjectFactory
	{
		get
		{
			if (_languageComboBox.SelectedItem != null)
			{
				return ((ImplObjectFactoryEntry)_languageComboBox.SelectedItem).Factory;
			}
			return null;
		}
	}

	public EmbeddedActionWizard()
	{
		InitializeComponent();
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
		ImplObjectFactoryEntry[] items = (from f in APEnvironment.CreateImplementationObjectFactories()
			where !(f is IImplementationObjectFactory2) || ((IImplementationObjectFactory2)f).IsAvailable
			select new ImplObjectFactoryEntry(f)).ToArray();
		_languageComboBox.Items.Clear();
		_languageComboBox.Items.AddRange(items);
		SelectLanguage(OptionsHelperEmbeddedActions.Language);
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.EmbeddedActionWizard));
		this._languageComboBox = new System.Windows.Forms.ComboBox();
		this._languageLabel = new System.Windows.Forms.Label();
		base.SuspendLayout();
		this._languageComboBox.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		componentResourceManager.ApplyResources(this._languageComboBox, "_languageComboBox");
		this._languageComboBox.Name = "_languageComboBox";
		this._languageComboBox.Sorted = true;
		componentResourceManager.ApplyResources(this._languageLabel, "_languageLabel");
		this._languageLabel.Name = "_languageLabel";
		componentResourceManager.ApplyResources(this, "$this");
		base.Controls.Add(this._languageComboBox);
		base.Controls.Add(this._languageLabel);
		base.Name = "EmbeddedActionWizard";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	public bool Validate(ref string stMessage, ref Control failedControl)
	{
		if (_languageComboBox.SelectedItem == null)
		{
			stMessage = APEnvironment.Engine.ResourceManager.GetString(typeof(Strings), "NoLanguageSelected");
			failedControl = _languageComboBox;
			return false;
		}
		OptionsHelperEmbeddedActions.Language = ((_languageComboBox.SelectedItem != null) ? ((ImplObjectFactoryEntry)_languageComboBox.SelectedItem).TypeGuidString : string.Empty);
		return true;
	}

	internal void SelectLanguage(string stLanguage)
	{
		if (_languageComboBox.Items.Count > 0)
		{
			int num = ImplObjectFactoryEntry.FindLanguage(_languageComboBox, stLanguage);
			if (num < 0)
			{
				num = 0;
			}
			_languageComboBox.SelectedIndex = num;
		}
	}
}
