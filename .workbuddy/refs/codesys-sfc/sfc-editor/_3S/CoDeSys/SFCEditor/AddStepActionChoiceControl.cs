using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class AddStepActionChoiceControl : UserControl, ICustomControlProvider
{
	private const string ID_LINK = "radioButton_Link";

	private const string ID_EMBEDD = "radioButton_Embedd";

	private const string ID_SET_AS_DEFAULT = "checkBox_SetAsDefault";

	private IContainer components;

	private RadioButton _radioButtonLink;

	private CheckBox _checkBoxSetDefault;

	private RadioButton _radioButtonEmbedd;

	public Control ControlPanel => this;

	public Control ControlToSelect => null;

	public IList<string> SubControlIDs
	{
		get
		{
			LList<string> lList = new LList<string>();
			lList.AddRange(new string[3] { "radioButton_Link", "radioButton_Embedd", "checkBox_SetAsDefault" });
			return lList;
		}
	}

	public AddStepActionChoiceControl()
	{
		InitializeComponent();
		_radioButtonLink.Checked = true;
		_radioButtonEmbedd.Checked = false;
		_checkBoxSetDefault.Checked = false;
	}

	public void Data(out bool bLink, out bool bEmbedd, out bool bSetAsDefault)
	{
		bLink = _radioButtonLink.Checked;
		bEmbedd = _radioButtonEmbedd.Checked;
		bSetAsDefault = _checkBoxSetDefault.Checked;
	}

	public string GetValue(string stSubControlID, out IList<string> AllowedValues)
	{
		AllowedValues = new List<string>();
		AllowedValues.Add("TRUE");
		AllowedValues.Add("FALSE");
		switch (stSubControlID)
		{
		case "radioButton_Link":
			if (!_radioButtonLink.Checked)
			{
				return "FALSE";
			}
			return "TRUE";
		case "radioButton_Embedd":
			if (!_radioButtonEmbedd.Checked)
			{
				return "FALSE";
			}
			return "TRUE";
		case "checkBox_SetAsDefault":
			if (!_checkBoxSetDefault.Checked)
			{
				return "FALSE";
			}
			return "TRUE";
		default:
			throw new ArgumentException("Invalid Control ID: " + stSubControlID);
		}
	}

	public void SetValue(string stSubControlID, string stValue)
	{
		bool flag = false;
		bool result;
		switch (stSubControlID)
		{
		case "radioButton_Link":
			if (bool.TryParse(stValue, out result))
			{
				_radioButtonLink.Checked = result;
			}
			else
			{
				flag = true;
			}
			break;
		case "radioButton_Embedd":
			if (bool.TryParse(stValue, out result))
			{
				_radioButtonEmbedd.Checked = result;
			}
			else
			{
				flag = true;
			}
			break;
		case "checkBox_SetAsDefault":
			if (bool.TryParse(stValue, out result))
			{
				_checkBoxSetDefault.Checked = result;
			}
			else
			{
				flag = true;
			}
			break;
		default:
			flag = true;
			break;
		}
		if (flag)
		{
			throw new ArgumentException("Invalid value '" + stValue + "' for Control ID: " + stSubControlID);
		}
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.AddStepActionChoiceControl));
		this._radioButtonLink = new System.Windows.Forms.RadioButton();
		this._checkBoxSetDefault = new System.Windows.Forms.CheckBox();
		this._radioButtonEmbedd = new System.Windows.Forms.RadioButton();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._radioButtonLink, "_radioButtonLink");
		this._radioButtonLink.Checked = true;
		this._radioButtonLink.Name = "_radioButtonLink";
		this._radioButtonLink.TabStop = true;
		this._radioButtonLink.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this._checkBoxSetDefault, "_checkBoxSetDefault");
		this._checkBoxSetDefault.Name = "_checkBoxSetDefault";
		this._checkBoxSetDefault.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this._radioButtonEmbedd, "_radioButtonEmbedd");
		this._radioButtonEmbedd.Name = "_radioButtonEmbedd";
		this._radioButtonEmbedd.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._radioButtonEmbedd);
		base.Controls.Add(this._checkBoxSetDefault);
		base.Controls.Add(this._radioButtonLink);
		base.Name = "AddStepActionChoiceControl";
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
