using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.NavigatorControl;

namespace _3S.CoDeSys.SFCEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_dlg_options_as_editor.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.Options.chm::/core_sfceditor_options_home.htm")]
public class OptionControl : UserControl
{
	private NumericUpDown _stepHeightNumeric;

	private Label _stepWidthLabel;

	private Label _stepHeightLabel;

	private Label _actionWidthLabel;

	private NumericUpDown _stepWidthNumeric;

	private NumericUpDown _actionWidthNumeric;

	private TabControl tabControl;

	private Label _qualifierWidthLabel;

	private NumericUpDown _qualifierWidthNumeric;

	private TabPage _layoutTabPage;

	private TabPage _viewTabPage;

	private GroupBox _propertiesGroupBox;

	private TreeTableView _showPropertiesTreeTableView;

	private GroupBox _elementsGroupBox;

	private Label _propertyWidthLabel;

	private NumericUpDown _propertyWidthNumeric;

	private GroupBox _onlineGroupBox;

	private CheckBox _stepTimeCheckBox;

	private GroupBox _viewFontGroupBox;

	private Button _fontButton;

	private FontDialog _fontDialog;

	private GroupBox _stepActionGroupBox;

	private ComboBox _comboBoxDefaultInsertionMethod;

	private Label _labelActionRefType;

	private GroupBox _groupBoxEmbedded;

	private CheckBox _cbShowEmbeddedObjects;

	private IContainer components;

	public OptionControl()
	{
		InitializeComponent();
		_stepHeightNumeric.Value = OptionsHelper.StepHeight;
		_stepWidthNumeric.Value = OptionsHelper.StepWidth;
		_actionWidthNumeric.Value = OptionsHelper.ActionWidth;
		_qualifierWidthNumeric.Value = OptionsHelper.QualifierWidth;
		_propertyWidthNumeric.Value = OptionsHelper.PropertyWidth;
		_stepTimeCheckBox.Checked = OptionsHelper.ShowOnlineStepTime;
		_comboBoxDefaultInsertionMethod.SelectedIndex = OptionsHelper.StepActionsDefaultInsertionMethod;
		_cbShowEmbeddedObjects.Checked = OptionsHelper.ShowEmbeddedObjects;
		try
		{
			_showPropertiesTreeTableView.BeginUpdate();
			_showPropertiesTreeTableView.Model = new ShowPropertiesTreeModel();
			_showPropertiesTreeTableView.ExpandAll();
		}
		finally
		{
			_showPropertiesTreeTableView.EndUpdate();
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

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_showPropertiesTreeTableView.FitToControl(bWithHeader: true, bLastColumnOnly: false, bAll: true);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.OptionControl));
		this._layoutTabPage = new System.Windows.Forms.TabPage();
		this._groupBoxEmbedded = new System.Windows.Forms.GroupBox();
		this._cbShowEmbeddedObjects = new System.Windows.Forms.CheckBox();
		this._stepActionGroupBox = new System.Windows.Forms.GroupBox();
		this._comboBoxDefaultInsertionMethod = new System.Windows.Forms.ComboBox();
		this._labelActionRefType = new System.Windows.Forms.Label();
		this._viewFontGroupBox = new System.Windows.Forms.GroupBox();
		this._fontButton = new System.Windows.Forms.Button();
		this._elementsGroupBox = new System.Windows.Forms.GroupBox();
		this._propertyWidthLabel = new System.Windows.Forms.Label();
		this._propertyWidthNumeric = new System.Windows.Forms.NumericUpDown();
		this._actionWidthLabel = new System.Windows.Forms.Label();
		this._stepWidthLabel = new System.Windows.Forms.Label();
		this._qualifierWidthLabel = new System.Windows.Forms.Label();
		this._stepWidthNumeric = new System.Windows.Forms.NumericUpDown();
		this._actionWidthNumeric = new System.Windows.Forms.NumericUpDown();
		this._stepHeightLabel = new System.Windows.Forms.Label();
		this._qualifierWidthNumeric = new System.Windows.Forms.NumericUpDown();
		this._stepHeightNumeric = new System.Windows.Forms.NumericUpDown();
		this.tabControl = new System.Windows.Forms.TabControl();
		this._viewTabPage = new System.Windows.Forms.TabPage();
		this._onlineGroupBox = new System.Windows.Forms.GroupBox();
		this._stepTimeCheckBox = new System.Windows.Forms.CheckBox();
		this._propertiesGroupBox = new System.Windows.Forms.GroupBox();
		this._showPropertiesTreeTableView = new _3S.CoDeSys.Controls.Controls.TreeTableView();
		this._fontDialog = new System.Windows.Forms.FontDialog();
		this._layoutTabPage.SuspendLayout();
		this._groupBoxEmbedded.SuspendLayout();
		this._stepActionGroupBox.SuspendLayout();
		this._viewFontGroupBox.SuspendLayout();
		this._elementsGroupBox.SuspendLayout();
		((System.ComponentModel.ISupportInitialize)this._propertyWidthNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._stepWidthNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._actionWidthNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._qualifierWidthNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._stepHeightNumeric).BeginInit();
		this.tabControl.SuspendLayout();
		this._viewTabPage.SuspendLayout();
		this._onlineGroupBox.SuspendLayout();
		this._propertiesGroupBox.SuspendLayout();
		base.SuspendLayout();
		this._layoutTabPage.Controls.Add(this._groupBoxEmbedded);
		this._layoutTabPage.Controls.Add(this._stepActionGroupBox);
		this._layoutTabPage.Controls.Add(this._viewFontGroupBox);
		this._layoutTabPage.Controls.Add(this._elementsGroupBox);
		resources.ApplyResources(this._layoutTabPage, "_layoutTabPage");
		this._layoutTabPage.Name = "_layoutTabPage";
		this._groupBoxEmbedded.Controls.Add(this._cbShowEmbeddedObjects);
		resources.ApplyResources(this._groupBoxEmbedded, "_groupBoxEmbedded");
		this._groupBoxEmbedded.Name = "_groupBoxEmbedded";
		this._groupBoxEmbedded.TabStop = false;
		resources.ApplyResources(this._cbShowEmbeddedObjects, "_cbShowEmbeddedObjects");
		this._cbShowEmbeddedObjects.Name = "_cbShowEmbeddedObjects";
		this._cbShowEmbeddedObjects.UseVisualStyleBackColor = true;
		this._stepActionGroupBox.Controls.Add(this._comboBoxDefaultInsertionMethod);
		this._stepActionGroupBox.Controls.Add(this._labelActionRefType);
		resources.ApplyResources(this._stepActionGroupBox, "_stepActionGroupBox");
		this._stepActionGroupBox.Name = "_stepActionGroupBox";
		this._stepActionGroupBox.TabStop = false;
		this._comboBoxDefaultInsertionMethod.FormattingEnabled = true;
		this._comboBoxDefaultInsertionMethod.Items.AddRange(new object[3]
		{
			resources.GetString("_comboBoxDefaultInsertionMethod.Items"),
			resources.GetString("_comboBoxDefaultInsertionMethod.Items1"),
			resources.GetString("_comboBoxDefaultInsertionMethod.Items2")
		});
		resources.ApplyResources(this._comboBoxDefaultInsertionMethod, "_comboBoxDefaultInsertionMethod");
		this._comboBoxDefaultInsertionMethod.Name = "_comboBoxDefaultInsertionMethod";
		resources.ApplyResources(this._labelActionRefType, "_labelActionRefType");
		this._labelActionRefType.Name = "_labelActionRefType";
		this._viewFontGroupBox.Controls.Add(this._fontButton);
		this._viewFontGroupBox.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._viewFontGroupBox, "_viewFontGroupBox");
		this._viewFontGroupBox.Name = "_viewFontGroupBox";
		this._viewFontGroupBox.TabStop = false;
		this._fontButton.BackColor = System.Drawing.Color.White;
		resources.ApplyResources(this._fontButton, "_fontButton");
		this._fontButton.ForeColor = System.Drawing.Color.Black;
		this._fontButton.Name = "_fontButton";
		this._fontButton.UseVisualStyleBackColor = false;
		this._fontButton.Click += new System.EventHandler(_fontButton_Click);
		this._elementsGroupBox.Controls.Add(this._propertyWidthLabel);
		this._elementsGroupBox.Controls.Add(this._propertyWidthNumeric);
		this._elementsGroupBox.Controls.Add(this._actionWidthLabel);
		this._elementsGroupBox.Controls.Add(this._stepWidthLabel);
		this._elementsGroupBox.Controls.Add(this._qualifierWidthLabel);
		this._elementsGroupBox.Controls.Add(this._stepWidthNumeric);
		this._elementsGroupBox.Controls.Add(this._actionWidthNumeric);
		this._elementsGroupBox.Controls.Add(this._stepHeightLabel);
		this._elementsGroupBox.Controls.Add(this._qualifierWidthNumeric);
		this._elementsGroupBox.Controls.Add(this._stepHeightNumeric);
		this._elementsGroupBox.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._elementsGroupBox, "_elementsGroupBox");
		this._elementsGroupBox.Name = "_elementsGroupBox";
		this._elementsGroupBox.TabStop = false;
		this._propertyWidthLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._propertyWidthLabel, "_propertyWidthLabel");
		this._propertyWidthLabel.Name = "_propertyWidthLabel";
		resources.ApplyResources(this._propertyWidthNumeric, "_propertyWidthNumeric");
		this._propertyWidthNumeric.Minimum = new decimal(new int[4] { 2, 0, 0, 0 });
		this._propertyWidthNumeric.Name = "_propertyWidthNumeric";
		this._propertyWidthNumeric.Value = new decimal(new int[4] { 2, 0, 0, 0 });
		this._actionWidthLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._actionWidthLabel, "_actionWidthLabel");
		this._actionWidthLabel.Name = "_actionWidthLabel";
		this._stepWidthLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._stepWidthLabel, "_stepWidthLabel");
		this._stepWidthLabel.Name = "_stepWidthLabel";
		this._qualifierWidthLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._qualifierWidthLabel, "_qualifierWidthLabel");
		this._qualifierWidthLabel.Name = "_qualifierWidthLabel";
		resources.ApplyResources(this._stepWidthNumeric, "_stepWidthNumeric");
		this._stepWidthNumeric.Minimum = new decimal(new int[4] { 2, 0, 0, 0 });
		this._stepWidthNumeric.Name = "_stepWidthNumeric";
		this._stepWidthNumeric.Value = new decimal(new int[4] { 2, 0, 0, 0 });
		resources.ApplyResources(this._actionWidthNumeric, "_actionWidthNumeric");
		this._actionWidthNumeric.Minimum = new decimal(new int[4] { 2, 0, 0, 0 });
		this._actionWidthNumeric.Name = "_actionWidthNumeric";
		this._actionWidthNumeric.Value = new decimal(new int[4] { 2, 0, 0, 0 });
		this._stepHeightLabel.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._stepHeightLabel, "_stepHeightLabel");
		this._stepHeightLabel.Name = "_stepHeightLabel";
		resources.ApplyResources(this._qualifierWidthNumeric, "_qualifierWidthNumeric");
		this._qualifierWidthNumeric.Minimum = new decimal(new int[4] { 2, 0, 0, 0 });
		this._qualifierWidthNumeric.Name = "_qualifierWidthNumeric";
		this._qualifierWidthNumeric.Value = new decimal(new int[4] { 2, 0, 0, 0 });
		resources.ApplyResources(this._stepHeightNumeric, "_stepHeightNumeric");
		this._stepHeightNumeric.Minimum = new decimal(new int[4] { 1, 0, 0, 0 });
		this._stepHeightNumeric.Name = "_stepHeightNumeric";
		this._stepHeightNumeric.Value = new decimal(new int[4] { 1, 0, 0, 0 });
		this.tabControl.Controls.Add(this._layoutTabPage);
		this.tabControl.Controls.Add(this._viewTabPage);
		resources.ApplyResources(this.tabControl, "tabControl");
		this.tabControl.Name = "tabControl";
		this.tabControl.SelectedIndex = 0;
		this._viewTabPage.Controls.Add(this._onlineGroupBox);
		this._viewTabPage.Controls.Add(this._propertiesGroupBox);
		resources.ApplyResources(this._viewTabPage, "_viewTabPage");
		this._viewTabPage.Name = "_viewTabPage";
		this._onlineGroupBox.Controls.Add(this._stepTimeCheckBox);
		this._onlineGroupBox.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._onlineGroupBox, "_onlineGroupBox");
		this._onlineGroupBox.Name = "_onlineGroupBox";
		this._onlineGroupBox.TabStop = false;
		resources.ApplyResources(this._stepTimeCheckBox, "_stepTimeCheckBox");
		this._stepTimeCheckBox.Name = "_stepTimeCheckBox";
		this._stepTimeCheckBox.UseVisualStyleBackColor = true;
		this._propertiesGroupBox.Controls.Add(this._showPropertiesTreeTableView);
		this._propertiesGroupBox.FlatStyle = System.Windows.Forms.FlatStyle.System;
		resources.ApplyResources(this._propertiesGroupBox, "_propertiesGroupBox");
		this._propertiesGroupBox.Name = "_propertiesGroupBox";
		this._propertiesGroupBox.TabStop = false;
		this._showPropertiesTreeTableView.AllowColumnReorder = false;
		resources.ApplyResources(this._showPropertiesTreeTableView, "_showPropertiesTreeTableView");
		this._showPropertiesTreeTableView.AutoRestoreSelection = false;
		this._showPropertiesTreeTableView.BackColor = System.Drawing.SystemColors.Window;
		this._showPropertiesTreeTableView.BorderStyle = System.Windows.Forms.BorderStyle.Fixed3D;
		this._showPropertiesTreeTableView.DoNotShrinkColumnsAutomatically = false;
		this._showPropertiesTreeTableView.ForceFocusOnClick = false;
		this._showPropertiesTreeTableView.GridLines = true;
		this._showPropertiesTreeTableView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.Clickable;
		this._showPropertiesTreeTableView.HideSelection = false;
		this._showPropertiesTreeTableView.ImmediateEdit = false;
		this._showPropertiesTreeTableView.Indent = 20;
		this._showPropertiesTreeTableView.KeepColumnWidthsAdjusted = false;
		this._showPropertiesTreeTableView.Model = null;
		this._showPropertiesTreeTableView.MultiSelect = false;
		this._showPropertiesTreeTableView.Name = "_showPropertiesTreeTableView";
		this._showPropertiesTreeTableView.NoSearchStrings = false;
		this._showPropertiesTreeTableView.OnlyWhenFocused = false;
		this._showPropertiesTreeTableView.OpenEditOnDblClk = true;
		this._showPropertiesTreeTableView.ReadOnly = false;
		this._showPropertiesTreeTableView.Scrollable = true;
		this._showPropertiesTreeTableView.ShowLines = true;
		this._showPropertiesTreeTableView.ShowPlusMinus = true;
		this._showPropertiesTreeTableView.ShowRootLines = true;
		this._showPropertiesTreeTableView.ToggleOnDblClk = false;
		this._fontDialog.ShowColor = true;
		this._fontDialog.ShowEffects = false;
		base.Controls.Add(this.tabControl);
		resources.ApplyResources(this, "$this");
		base.Name = "OptionControl";
		this._layoutTabPage.ResumeLayout(false);
		this._groupBoxEmbedded.ResumeLayout(false);
		this._groupBoxEmbedded.PerformLayout();
		this._stepActionGroupBox.ResumeLayout(false);
		this._stepActionGroupBox.PerformLayout();
		this._viewFontGroupBox.ResumeLayout(false);
		this._elementsGroupBox.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._propertyWidthNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._stepWidthNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._actionWidthNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._qualifierWidthNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._stepHeightNumeric).EndInit();
		this.tabControl.ResumeLayout(false);
		this._viewTabPage.ResumeLayout(false);
		this._onlineGroupBox.ResumeLayout(false);
		this._onlineGroupBox.PerformLayout();
		this._propertiesGroupBox.ResumeLayout(false);
		base.ResumeLayout(false);
	}

	public bool Save(ref string stMessage, ref Control failedControl)
	{
		OptionsHelper.ActionWidth = (int)_actionWidthNumeric.Value;
		OptionsHelper.StepWidth = (int)_stepWidthNumeric.Value;
		OptionsHelper.StepHeight = (int)_stepHeightNumeric.Value;
		OptionsHelper.QualifierWidth = (int)_qualifierWidthNumeric.Value;
		OptionsHelper.PropertyWidth = (int)_propertyWidthNumeric.Value;
		OptionsHelper.ShowOnlineStepTime = _stepTimeCheckBox.Checked;
		OptionsHelper.StepActionsDefaultInsertionMethod = _comboBoxDefaultInsertionMethod.SelectedIndex;
		(_showPropertiesTreeTableView.Model as ShowPropertiesTreeModel).Flush();
		if (OptionsHelper.ShowEmbeddedObjects != _cbShowEmbeddedObjects.Checked)
		{
			OptionsHelper.ShowEmbeddedObjects = _cbShowEmbeddedObjects.Checked;
			if (APEnvironment.Engine.Frame != null)
			{
				IView[] views = APEnvironment.Engine.Frame.GetViews();
				if (views != null)
				{
					IView[] array = views;
					foreach (IView val in array)
					{
						if (val is INavigatorControl)
						{
							((INavigatorControl)((val is INavigatorControl) ? val : null)).Refill();
						}
					}
				}
			}
		}
		return true;
	}

	private void _fontButton_Click(object sender, EventArgs e)
	{
		string stFontName = TextOptionsHelper.Font;
		float fFontSize = TextOptionsHelper.FontSize;
		FontStyle fontStyle = FontStyle.Regular;
		_fontDialog.Font = CombineFont(stFontName, fFontSize, fontStyle);
		if (_fontDialog.ShowDialog(this) == DialogResult.OK)
		{
			SplitFont(_fontDialog.Font, out stFontName, out fFontSize, out fontStyle);
			if (!_fontDialog.Font.FontFamily.IsStyleAvailable(FontStyle.Regular))
			{
				string text = string.Format(Strings.GetString("WrongFont"), stFontName);
				APEnvironment.Engine.MessageService.Error(text);
			}
			else
			{
				TextOptionsHelper.Font = stFontName;
				TextOptionsHelper.FontSize = fFontSize;
				_fontButton.Font = CombineFont(stFontName, fFontSize, FontStyle.Regular);
			}
		}
	}

	private Font CombineFont(string stFontName, float fFontSize, FontStyle fontStyle)
	{
		return new Font(stFontName, fFontSize, fontStyle);
	}

	private void SplitFont(Font font, out string stFontName, out float fFontSize, out FontStyle fontStyle)
	{
		stFontName = font.Name;
		fFontSize = font.Size;
		fontStyle = font.Style;
	}
}
