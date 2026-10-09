using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[AssociatedOnlineHelpTopic("codesys.chm::/_cds_dlg_options_fup_kop_awl.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.Options.chm::/core_nwleditor_options_home.htm")]
public class OptionControl : UserControl
{
	private TabPage _generalTabPage;

	private TabControl _tabControl;

	private CheckBox _showNetworkTitleCheckBox;

	private CheckBox _showNetworkCommentCheckBox;

	private CheckBox _showOperandComment;

	private CheckBox _showSymbolCommentCheckBox;

	private CheckBox _showSymbolAddressCheckBox;

	private CheckBox _fixedSizeCheckBox;

	private CheckBox _showBoxIconCheckBox;

	private TabPage _ldTabPage;

	private TabPage _fbdTabPage;

	private TabPage _ilTabPage;

	private TabPage _printTabPage;

	private CheckBox _straightLinesCheckBox;

	private CheckBox _lineBreaksLDCheckBox;

	private CheckBox _lineBreaksFBDCheckBox;

	private GroupBox _viewGeneralGroupBox;

	private GroupBox _behaviourGeneralGroupBox;

	private CheckBox _emptyFBPinsCheckBox;

	private CheckBox _placeholderOperandCheckBox;

	private GroupBox _viewFBDGroupBox;

	private GroupBox _viewLDGroupBox;

	private GroupBox _behaviourFBDGroupBox;

	private GroupBox _fitOptionsGroupBox;

	private ComboBox _defaultNetworkFBDContentComboBox;

	private Label _defaultNetworkFBDContentLabel;

	private GroupBox _behaviourLDGroupBox;

	private ComboBox _defaultNetworkLDContentComboBox;

	private Label _defaultNetworkLDContent;

	private GroupBox _behaviourILGroupBox;

	private ComboBox _defaultNetworkILContentComboBox;

	private Label _defaultNetworkILContent;

	private GroupBox _viewILGroupBox;

	private ComboBox _afterInsertionSelectFBDComboBox;

	private Label _afterInsertionFBDLabel;

	private ComboBox _afterInsertionSelectLDComboBox;

	private Label _afterInsertionLDLabel;

	private ComboBox _afterInsertionSelectILComboBox;

	private Label _afterInsertionILLabel;

	private IconComboBox _fitMethodIconComboBox;

	private Label _fitMethodLabel;

	private CheckBox _markConnectionsCheckBox;

	private CheckBox _avoidCutCheckBox;

	private GroupBox _viewFontGroupBox;

	private Button _fontButton;

	private FontDialog _fontDialog;

	private Button _editOperandSizesButton;

	private CheckBox _showNetworkSeparatorsCheckBox;

	private CheckBox _enableILCheckBox;

	private Container components;

	public OptionControl()
	{
		InitializeComponent();
		_straightLinesCheckBox.Checked = Options.Singleton.DisplayStraightConnections;
		_lineBreaksLDCheckBox.Checked = Options.Singleton.NetworkLinebreaksLD;
		_lineBreaksFBDCheckBox.Checked = Options.Singleton.NetworkLinebreaksFBD;
		_showNetworkTitleCheckBox.Checked = Options.Singleton.ShowNetworkTitle;
		_showNetworkCommentCheckBox.Checked = Options.Singleton.ShowNetworkComment;
		_showOperandComment.Checked = Options.Singleton.ShowOperandComment;
		_showSymbolCommentCheckBox.Checked = Options.Singleton.ShowSymbolComment;
		_showSymbolAddressCheckBox.Checked = Options.Singleton.ShowSymbolAddress;
		_fixedSizeCheckBox.Checked = Options.Singleton.FixedSizeOperand;
		_showBoxIconCheckBox.Checked = Options.Singleton.ShowBoxIcon;
		_emptyFBPinsCheckBox.Checked = Options.Singleton.EmptyFBPins;
		_placeholderOperandCheckBox.Checked = Options.Singleton.PlaceholderOperand;
		_showNetworkSeparatorsCheckBox.Checked = Options.Singleton.ShowNetworkSeparators;
		_defaultNetworkFBDContentComboBox.SelectedIndex = Options.Singleton.DefaultFBDNetworkContent;
		_defaultNetworkLDContentComboBox.SelectedIndex = Options.Singleton.DefaultLDNetworkContent;
		_defaultNetworkILContentComboBox.SelectedIndex = Options.Singleton.DefaultILNetworkContent;
		_afterInsertionSelectFBDComboBox.SelectedIndex = Options.Singleton.AfterInsertionSelectFBD;
		_afterInsertionSelectLDComboBox.SelectedIndex = Options.Singleton.AfterInsertionSelectLD;
		_afterInsertionSelectILComboBox.SelectedIndex = Options.Singleton.AfterInsertionSelectIL;
		fixedSizeCheckBox_CheckedChanged(null, null);
		_defaultNetworkFBDContentComboBox_SelectedIndexChanged(null, null);
		_defaultNetworkLDContentComboBox_SelectedIndexChanged(null, null);
		_defaultNetworkILContentComboBox_SelectedIndexChanged(null, null);
		_fitMethodIconComboBox.Items.Add(new IconComboBoxItem(Strings.PrintPoster, Icons.PrintPoster, null));
		_fitMethodIconComboBox.Items.Add(new IconComboBoxItem(Strings.PrintShrink, Icons.PrintShrink, null));
		_fitMethodIconComboBox.SelectedIndex = Options.Singleton.PrintFitMethod;
		_fitMethodIconComboBox_SelectedIndexChanged(null, null);
		_avoidCutCheckBox.Checked = Options.Singleton.PrintAvoidElementsCut;
		_markConnectionsCheckBox.Checked = Options.Singleton.PrintMarkConnections;
		_markConnectionsCheckBox.Enabled = _avoidCutCheckBox.Enabled && _avoidCutCheckBox.Checked;
		bool bByHook = false;
		bool flag = !Common.IsILDisabled(out bByHook);
		_enableILCheckBox.Visible = !(!flag && bByHook);
		_enableILCheckBox.Checked = Options.Singleton.EnableIL;
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.NWLEditor.OptionControl));
		this._generalTabPage = new System.Windows.Forms.TabPage();
		this._editOperandSizesButton = new System.Windows.Forms.Button();
		this._viewFontGroupBox = new System.Windows.Forms.GroupBox();
		this._fontButton = new System.Windows.Forms.Button();
		this._behaviourGeneralGroupBox = new System.Windows.Forms.GroupBox();
		this._placeholderOperandCheckBox = new System.Windows.Forms.CheckBox();
		this._emptyFBPinsCheckBox = new System.Windows.Forms.CheckBox();
		this._viewGeneralGroupBox = new System.Windows.Forms.GroupBox();
		this._showNetworkSeparatorsCheckBox = new System.Windows.Forms.CheckBox();
		this._showNetworkTitleCheckBox = new System.Windows.Forms.CheckBox();
		this._showBoxIconCheckBox = new System.Windows.Forms.CheckBox();
		this._showNetworkCommentCheckBox = new System.Windows.Forms.CheckBox();
		this._showOperandComment = new System.Windows.Forms.CheckBox();
		this._showSymbolCommentCheckBox = new System.Windows.Forms.CheckBox();
		this._showSymbolAddressCheckBox = new System.Windows.Forms.CheckBox();
		this._fixedSizeCheckBox = new System.Windows.Forms.CheckBox();
		this._tabControl = new System.Windows.Forms.TabControl();
		this._fbdTabPage = new System.Windows.Forms.TabPage();
		this._behaviourFBDGroupBox = new System.Windows.Forms.GroupBox();
		this._afterInsertionSelectFBDComboBox = new System.Windows.Forms.ComboBox();
		this._afterInsertionFBDLabel = new System.Windows.Forms.Label();
		this._defaultNetworkFBDContentComboBox = new System.Windows.Forms.ComboBox();
		this._defaultNetworkFBDContentLabel = new System.Windows.Forms.Label();
		this._viewFBDGroupBox = new System.Windows.Forms.GroupBox();
		this._straightLinesCheckBox = new System.Windows.Forms.CheckBox();
		this._lineBreaksFBDCheckBox = new System.Windows.Forms.CheckBox();
		this._ldTabPage = new System.Windows.Forms.TabPage();
		this._behaviourLDGroupBox = new System.Windows.Forms.GroupBox();
		this._afterInsertionSelectLDComboBox = new System.Windows.Forms.ComboBox();
		this._afterInsertionLDLabel = new System.Windows.Forms.Label();
		this._defaultNetworkLDContentComboBox = new System.Windows.Forms.ComboBox();
		this._defaultNetworkLDContent = new System.Windows.Forms.Label();
		this._viewLDGroupBox = new System.Windows.Forms.GroupBox();
		this._lineBreaksLDCheckBox = new System.Windows.Forms.CheckBox();
		this._ilTabPage = new System.Windows.Forms.TabPage();
		this._viewILGroupBox = new System.Windows.Forms.GroupBox();
		this._behaviourILGroupBox = new System.Windows.Forms.GroupBox();
		this._afterInsertionSelectILComboBox = new System.Windows.Forms.ComboBox();
		this._afterInsertionILLabel = new System.Windows.Forms.Label();
		this._defaultNetworkILContentComboBox = new System.Windows.Forms.ComboBox();
		this._defaultNetworkILContent = new System.Windows.Forms.Label();
		this._printTabPage = new System.Windows.Forms.TabPage();
		this._fitOptionsGroupBox = new System.Windows.Forms.GroupBox();
		this._markConnectionsCheckBox = new System.Windows.Forms.CheckBox();
		this._avoidCutCheckBox = new System.Windows.Forms.CheckBox();
		this._fitMethodLabel = new System.Windows.Forms.Label();
		this._fitMethodIconComboBox = new _3S.CoDeSys.Controls.Controls.IconComboBox();
		this._fontDialog = new System.Windows.Forms.FontDialog();
		this._enableILCheckBox = new System.Windows.Forms.CheckBox();
		this._generalTabPage.SuspendLayout();
		this._viewFontGroupBox.SuspendLayout();
		this._behaviourGeneralGroupBox.SuspendLayout();
		this._viewGeneralGroupBox.SuspendLayout();
		this._tabControl.SuspendLayout();
		this._fbdTabPage.SuspendLayout();
		this._behaviourFBDGroupBox.SuspendLayout();
		this._viewFBDGroupBox.SuspendLayout();
		this._ldTabPage.SuspendLayout();
		this._behaviourLDGroupBox.SuspendLayout();
		this._viewLDGroupBox.SuspendLayout();
		this._ilTabPage.SuspendLayout();
		this._viewILGroupBox.SuspendLayout();
		this._behaviourILGroupBox.SuspendLayout();
		this._printTabPage.SuspendLayout();
		this._fitOptionsGroupBox.SuspendLayout();
		base.SuspendLayout();
		this._generalTabPage.Controls.Add(this._editOperandSizesButton);
		this._generalTabPage.Controls.Add(this._viewFontGroupBox);
		this._generalTabPage.Controls.Add(this._behaviourGeneralGroupBox);
		this._generalTabPage.Controls.Add(this._viewGeneralGroupBox);
		this._generalTabPage.Controls.Add(this._fixedSizeCheckBox);
		resources.ApplyResources(this._generalTabPage, "_generalTabPage");
		this._generalTabPage.Name = "_generalTabPage";
		this._generalTabPage.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._editOperandSizesButton, "_editOperandSizesButton");
		this._editOperandSizesButton.Name = "_editOperandSizesButton";
		this._editOperandSizesButton.UseVisualStyleBackColor = true;
		this._editOperandSizesButton.Click += new System.EventHandler(_editOperandSizesButton_Click);
		this._viewFontGroupBox.Controls.Add(this._fontButton);
		resources.ApplyResources(this._viewFontGroupBox, "_viewFontGroupBox");
		this._viewFontGroupBox.Name = "_viewFontGroupBox";
		this._viewFontGroupBox.TabStop = false;
		this._fontButton.BackColor = System.Drawing.Color.White;
		resources.ApplyResources(this._fontButton, "_fontButton");
		this._fontButton.ForeColor = System.Drawing.Color.Black;
		this._fontButton.Name = "_fontButton";
		this._fontButton.UseVisualStyleBackColor = false;
		this._fontButton.Click += new System.EventHandler(_fontButton_Click);
		this._behaviourGeneralGroupBox.Controls.Add(this._placeholderOperandCheckBox);
		this._behaviourGeneralGroupBox.Controls.Add(this._emptyFBPinsCheckBox);
		resources.ApplyResources(this._behaviourGeneralGroupBox, "_behaviourGeneralGroupBox");
		this._behaviourGeneralGroupBox.Name = "_behaviourGeneralGroupBox";
		this._behaviourGeneralGroupBox.TabStop = false;
		resources.ApplyResources(this._placeholderOperandCheckBox, "_placeholderOperandCheckBox");
		this._placeholderOperandCheckBox.Name = "_placeholderOperandCheckBox";
		this._placeholderOperandCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._emptyFBPinsCheckBox, "_emptyFBPinsCheckBox");
		this._emptyFBPinsCheckBox.Name = "_emptyFBPinsCheckBox";
		this._emptyFBPinsCheckBox.UseVisualStyleBackColor = true;
		this._viewGeneralGroupBox.Controls.Add(this._showNetworkSeparatorsCheckBox);
		this._viewGeneralGroupBox.Controls.Add(this._showNetworkTitleCheckBox);
		this._viewGeneralGroupBox.Controls.Add(this._showBoxIconCheckBox);
		this._viewGeneralGroupBox.Controls.Add(this._showNetworkCommentCheckBox);
		this._viewGeneralGroupBox.Controls.Add(this._showOperandComment);
		this._viewGeneralGroupBox.Controls.Add(this._showSymbolCommentCheckBox);
		this._viewGeneralGroupBox.Controls.Add(this._showSymbolAddressCheckBox);
		resources.ApplyResources(this._viewGeneralGroupBox, "_viewGeneralGroupBox");
		this._viewGeneralGroupBox.Name = "_viewGeneralGroupBox";
		this._viewGeneralGroupBox.TabStop = false;
		resources.ApplyResources(this._showNetworkSeparatorsCheckBox, "_showNetworkSeparatorsCheckBox");
		this._showNetworkSeparatorsCheckBox.Name = "_showNetworkSeparatorsCheckBox";
		this._showNetworkSeparatorsCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showNetworkTitleCheckBox, "_showNetworkTitleCheckBox");
		this._showNetworkTitleCheckBox.Name = "_showNetworkTitleCheckBox";
		this._showNetworkTitleCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showBoxIconCheckBox, "_showBoxIconCheckBox");
		this._showBoxIconCheckBox.Name = "_showBoxIconCheckBox";
		this._showBoxIconCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showNetworkCommentCheckBox, "_showNetworkCommentCheckBox");
		this._showNetworkCommentCheckBox.Name = "_showNetworkCommentCheckBox";
		this._showNetworkCommentCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showOperandComment, "_showOperandComment");
		this._showOperandComment.Name = "_showOperandComment";
		this._showOperandComment.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showSymbolCommentCheckBox, "_showSymbolCommentCheckBox");
		this._showSymbolCommentCheckBox.Name = "_showSymbolCommentCheckBox";
		this._showSymbolCommentCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._showSymbolAddressCheckBox, "_showSymbolAddressCheckBox");
		this._showSymbolAddressCheckBox.Name = "_showSymbolAddressCheckBox";
		this._showSymbolAddressCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._fixedSizeCheckBox, "_fixedSizeCheckBox");
		this._fixedSizeCheckBox.Name = "_fixedSizeCheckBox";
		this._fixedSizeCheckBox.UseVisualStyleBackColor = true;
		this._fixedSizeCheckBox.CheckedChanged += new System.EventHandler(fixedSizeCheckBox_CheckedChanged);
		this._tabControl.Controls.Add(this._generalTabPage);
		this._tabControl.Controls.Add(this._fbdTabPage);
		this._tabControl.Controls.Add(this._ldTabPage);
		this._tabControl.Controls.Add(this._ilTabPage);
		this._tabControl.Controls.Add(this._printTabPage);
		resources.ApplyResources(this._tabControl, "_tabControl");
		this._tabControl.Name = "_tabControl";
		this._tabControl.SelectedIndex = 0;
		this._fbdTabPage.Controls.Add(this._behaviourFBDGroupBox);
		this._fbdTabPage.Controls.Add(this._viewFBDGroupBox);
		resources.ApplyResources(this._fbdTabPage, "_fbdTabPage");
		this._fbdTabPage.Name = "_fbdTabPage";
		this._fbdTabPage.UseVisualStyleBackColor = true;
		this._behaviourFBDGroupBox.Controls.Add(this._afterInsertionSelectFBDComboBox);
		this._behaviourFBDGroupBox.Controls.Add(this._afterInsertionFBDLabel);
		this._behaviourFBDGroupBox.Controls.Add(this._defaultNetworkFBDContentComboBox);
		this._behaviourFBDGroupBox.Controls.Add(this._defaultNetworkFBDContentLabel);
		resources.ApplyResources(this._behaviourFBDGroupBox, "_behaviourFBDGroupBox");
		this._behaviourFBDGroupBox.Name = "_behaviourFBDGroupBox";
		this._behaviourFBDGroupBox.TabStop = false;
		this._afterInsertionSelectFBDComboBox.FormattingEnabled = true;
		this._afterInsertionSelectFBDComboBox.Items.AddRange(new object[2]
		{
			resources.GetString("_afterInsertionSelectFBDComboBox.Items"),
			resources.GetString("_afterInsertionSelectFBDComboBox.Items1")
		});
		resources.ApplyResources(this._afterInsertionSelectFBDComboBox, "_afterInsertionSelectFBDComboBox");
		this._afterInsertionSelectFBDComboBox.Name = "_afterInsertionSelectFBDComboBox";
		resources.ApplyResources(this._afterInsertionFBDLabel, "_afterInsertionFBDLabel");
		this._afterInsertionFBDLabel.Name = "_afterInsertionFBDLabel";
		this._defaultNetworkFBDContentComboBox.FormattingEnabled = true;
		this._defaultNetworkFBDContentComboBox.Items.AddRange(new object[3]
		{
			resources.GetString("_defaultNetworkFBDContentComboBox.Items"),
			resources.GetString("_defaultNetworkFBDContentComboBox.Items1"),
			resources.GetString("_defaultNetworkFBDContentComboBox.Items2")
		});
		resources.ApplyResources(this._defaultNetworkFBDContentComboBox, "_defaultNetworkFBDContentComboBox");
		this._defaultNetworkFBDContentComboBox.Name = "_defaultNetworkFBDContentComboBox";
		this._defaultNetworkFBDContentComboBox.SelectedIndexChanged += new System.EventHandler(_defaultNetworkFBDContentComboBox_SelectedIndexChanged);
		resources.ApplyResources(this._defaultNetworkFBDContentLabel, "_defaultNetworkFBDContentLabel");
		this._defaultNetworkFBDContentLabel.Name = "_defaultNetworkFBDContentLabel";
		this._viewFBDGroupBox.Controls.Add(this._straightLinesCheckBox);
		this._viewFBDGroupBox.Controls.Add(this._lineBreaksFBDCheckBox);
		resources.ApplyResources(this._viewFBDGroupBox, "_viewFBDGroupBox");
		this._viewFBDGroupBox.Name = "_viewFBDGroupBox";
		this._viewFBDGroupBox.TabStop = false;
		resources.ApplyResources(this._straightLinesCheckBox, "_straightLinesCheckBox");
		this._straightLinesCheckBox.Name = "_straightLinesCheckBox";
		this._straightLinesCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._lineBreaksFBDCheckBox, "_lineBreaksFBDCheckBox");
		this._lineBreaksFBDCheckBox.Name = "_lineBreaksFBDCheckBox";
		this._lineBreaksFBDCheckBox.UseVisualStyleBackColor = true;
		this._ldTabPage.Controls.Add(this._behaviourLDGroupBox);
		this._ldTabPage.Controls.Add(this._viewLDGroupBox);
		resources.ApplyResources(this._ldTabPage, "_ldTabPage");
		this._ldTabPage.Name = "_ldTabPage";
		this._ldTabPage.UseVisualStyleBackColor = true;
		this._behaviourLDGroupBox.Controls.Add(this._afterInsertionSelectLDComboBox);
		this._behaviourLDGroupBox.Controls.Add(this._afterInsertionLDLabel);
		this._behaviourLDGroupBox.Controls.Add(this._defaultNetworkLDContentComboBox);
		this._behaviourLDGroupBox.Controls.Add(this._defaultNetworkLDContent);
		resources.ApplyResources(this._behaviourLDGroupBox, "_behaviourLDGroupBox");
		this._behaviourLDGroupBox.Name = "_behaviourLDGroupBox";
		this._behaviourLDGroupBox.TabStop = false;
		this._afterInsertionSelectLDComboBox.FormattingEnabled = true;
		this._afterInsertionSelectLDComboBox.Items.AddRange(new object[2]
		{
			resources.GetString("_afterInsertionSelectLDComboBox.Items"),
			resources.GetString("_afterInsertionSelectLDComboBox.Items1")
		});
		resources.ApplyResources(this._afterInsertionSelectLDComboBox, "_afterInsertionSelectLDComboBox");
		this._afterInsertionSelectLDComboBox.Name = "_afterInsertionSelectLDComboBox";
		resources.ApplyResources(this._afterInsertionLDLabel, "_afterInsertionLDLabel");
		this._afterInsertionLDLabel.Name = "_afterInsertionLDLabel";
		this._defaultNetworkLDContentComboBox.FormattingEnabled = true;
		this._defaultNetworkLDContentComboBox.Items.AddRange(new object[3]
		{
			resources.GetString("_defaultNetworkLDContentComboBox.Items"),
			resources.GetString("_defaultNetworkLDContentComboBox.Items1"),
			resources.GetString("_defaultNetworkLDContentComboBox.Items2")
		});
		resources.ApplyResources(this._defaultNetworkLDContentComboBox, "_defaultNetworkLDContentComboBox");
		this._defaultNetworkLDContentComboBox.Name = "_defaultNetworkLDContentComboBox";
		this._defaultNetworkLDContentComboBox.SelectedIndexChanged += new System.EventHandler(_defaultNetworkLDContentComboBox_SelectedIndexChanged);
		resources.ApplyResources(this._defaultNetworkLDContent, "_defaultNetworkLDContent");
		this._defaultNetworkLDContent.Name = "_defaultNetworkLDContent";
		this._viewLDGroupBox.Controls.Add(this._lineBreaksLDCheckBox);
		resources.ApplyResources(this._viewLDGroupBox, "_viewLDGroupBox");
		this._viewLDGroupBox.Name = "_viewLDGroupBox";
		this._viewLDGroupBox.TabStop = false;
		resources.ApplyResources(this._lineBreaksLDCheckBox, "_lineBreaksLDCheckBox");
		this._lineBreaksLDCheckBox.Name = "_lineBreaksLDCheckBox";
		this._lineBreaksLDCheckBox.UseVisualStyleBackColor = true;
		this._ilTabPage.Controls.Add(this._viewILGroupBox);
		this._ilTabPage.Controls.Add(this._behaviourILGroupBox);
		resources.ApplyResources(this._ilTabPage, "_ilTabPage");
		this._ilTabPage.Name = "_ilTabPage";
		this._ilTabPage.UseVisualStyleBackColor = true;
		this._viewILGroupBox.Controls.Add(this._enableILCheckBox);
		resources.ApplyResources(this._viewILGroupBox, "_viewILGroupBox");
		this._viewILGroupBox.Name = "_viewILGroupBox";
		this._viewILGroupBox.TabStop = false;
		this._behaviourILGroupBox.Controls.Add(this._afterInsertionSelectILComboBox);
		this._behaviourILGroupBox.Controls.Add(this._afterInsertionILLabel);
		this._behaviourILGroupBox.Controls.Add(this._defaultNetworkILContentComboBox);
		this._behaviourILGroupBox.Controls.Add(this._defaultNetworkILContent);
		resources.ApplyResources(this._behaviourILGroupBox, "_behaviourILGroupBox");
		this._behaviourILGroupBox.Name = "_behaviourILGroupBox";
		this._behaviourILGroupBox.TabStop = false;
		this._afterInsertionSelectILComboBox.FormattingEnabled = true;
		this._afterInsertionSelectILComboBox.Items.AddRange(new object[2]
		{
			resources.GetString("_afterInsertionSelectILComboBox.Items"),
			resources.GetString("_afterInsertionSelectILComboBox.Items1")
		});
		resources.ApplyResources(this._afterInsertionSelectILComboBox, "_afterInsertionSelectILComboBox");
		this._afterInsertionSelectILComboBox.Name = "_afterInsertionSelectILComboBox";
		resources.ApplyResources(this._afterInsertionILLabel, "_afterInsertionILLabel");
		this._afterInsertionILLabel.Name = "_afterInsertionILLabel";
		this._defaultNetworkILContentComboBox.FormattingEnabled = true;
		this._defaultNetworkILContentComboBox.Items.AddRange(new object[3]
		{
			resources.GetString("_defaultNetworkILContentComboBox.Items"),
			resources.GetString("_defaultNetworkILContentComboBox.Items1"),
			resources.GetString("_defaultNetworkILContentComboBox.Items2")
		});
		resources.ApplyResources(this._defaultNetworkILContentComboBox, "_defaultNetworkILContentComboBox");
		this._defaultNetworkILContentComboBox.Name = "_defaultNetworkILContentComboBox";
		this._defaultNetworkILContentComboBox.SelectedIndexChanged += new System.EventHandler(_defaultNetworkILContentComboBox_SelectedIndexChanged);
		resources.ApplyResources(this._defaultNetworkILContent, "_defaultNetworkILContent");
		this._defaultNetworkILContent.Name = "_defaultNetworkILContent";
		this._printTabPage.Controls.Add(this._fitOptionsGroupBox);
		resources.ApplyResources(this._printTabPage, "_printTabPage");
		this._printTabPage.Name = "_printTabPage";
		this._printTabPage.UseVisualStyleBackColor = true;
		this._fitOptionsGroupBox.Controls.Add(this._markConnectionsCheckBox);
		this._fitOptionsGroupBox.Controls.Add(this._avoidCutCheckBox);
		this._fitOptionsGroupBox.Controls.Add(this._fitMethodLabel);
		this._fitOptionsGroupBox.Controls.Add(this._fitMethodIconComboBox);
		resources.ApplyResources(this._fitOptionsGroupBox, "_fitOptionsGroupBox");
		this._fitOptionsGroupBox.Name = "_fitOptionsGroupBox";
		this._fitOptionsGroupBox.TabStop = false;
		resources.ApplyResources(this._markConnectionsCheckBox, "_markConnectionsCheckBox");
		this._markConnectionsCheckBox.Name = "_markConnectionsCheckBox";
		this._markConnectionsCheckBox.UseVisualStyleBackColor = true;
		resources.ApplyResources(this._avoidCutCheckBox, "_avoidCutCheckBox");
		this._avoidCutCheckBox.Name = "_avoidCutCheckBox";
		this._avoidCutCheckBox.UseVisualStyleBackColor = true;
		this._avoidCutCheckBox.CheckedChanged += new System.EventHandler(_avoidCutCheckBox_CheckedChanged);
		resources.ApplyResources(this._fitMethodLabel, "_fitMethodLabel");
		this._fitMethodLabel.Name = "_fitMethodLabel";
		this._fitMethodIconComboBox.DrawMode = System.Windows.Forms.DrawMode.OwnerDrawFixed;
		this._fitMethodIconComboBox.DropDownStyle = System.Windows.Forms.ComboBoxStyle.DropDownList;
		this._fitMethodIconComboBox.FormattingEnabled = true;
		resources.ApplyResources(this._fitMethodIconComboBox, "_fitMethodIconComboBox");
		this._fitMethodIconComboBox.Name = "_fitMethodIconComboBox";
		this._fitMethodIconComboBox.SelectedIndexChanged += new System.EventHandler(_fitMethodIconComboBox_SelectedIndexChanged);
		this._fontDialog.ShowColor = true;
		this._fontDialog.ShowEffects = false;
		resources.ApplyResources(this._enableILCheckBox, "_enableILCheckBox");
		this._enableILCheckBox.Name = "_enableILCheckBox";
		this._enableILCheckBox.UseVisualStyleBackColor = true;
		base.Controls.Add(this._tabControl);
		resources.ApplyResources(this, "$this");
		base.Name = "OptionControl";
		this._generalTabPage.ResumeLayout(false);
		this._viewFontGroupBox.ResumeLayout(false);
		this._behaviourGeneralGroupBox.ResumeLayout(false);
		this._viewGeneralGroupBox.ResumeLayout(false);
		this._tabControl.ResumeLayout(false);
		this._fbdTabPage.ResumeLayout(false);
		this._behaviourFBDGroupBox.ResumeLayout(false);
		this._behaviourFBDGroupBox.PerformLayout();
		this._viewFBDGroupBox.ResumeLayout(false);
		this._ldTabPage.ResumeLayout(false);
		this._behaviourLDGroupBox.ResumeLayout(false);
		this._behaviourLDGroupBox.PerformLayout();
		this._viewLDGroupBox.ResumeLayout(false);
		this._ilTabPage.ResumeLayout(false);
		this._viewILGroupBox.ResumeLayout(false);
		this._viewILGroupBox.PerformLayout();
		this._behaviourILGroupBox.ResumeLayout(false);
		this._behaviourILGroupBox.PerformLayout();
		this._printTabPage.ResumeLayout(false);
		this._fitOptionsGroupBox.ResumeLayout(false);
		this._fitOptionsGroupBox.PerformLayout();
		base.ResumeLayout(false);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	public bool Save(ref string stMessage, ref Control failedControl)
	{
		Options.Singleton.DisplayStraightConnections = _straightLinesCheckBox.Checked;
		Options.Singleton.NetworkLinebreaksLD = _lineBreaksLDCheckBox.Checked;
		Options.Singleton.NetworkLinebreaksFBD = _lineBreaksFBDCheckBox.Checked;
		Options.Singleton.ShowNetworkTitle = _showNetworkTitleCheckBox.Checked;
		Options.Singleton.ShowNetworkComment = _showNetworkCommentCheckBox.Checked;
		Options.Singleton.ShowOperandComment = _showOperandComment.Checked;
		Options.Singleton.ShowSymbolComment = _showSymbolCommentCheckBox.Checked;
		Options.Singleton.ShowSymbolAddress = _showSymbolAddressCheckBox.Checked;
		Options.Singleton.FixedSizeOperand = _fixedSizeCheckBox.Checked;
		Options.Singleton.ShowBoxIcon = _showBoxIconCheckBox.Checked;
		Options.Singleton.EmptyFBPins = _emptyFBPinsCheckBox.Checked;
		Options.Singleton.PlaceholderOperand = _placeholderOperandCheckBox.Checked;
		Options.Singleton.DefaultFBDNetworkContent = _defaultNetworkFBDContentComboBox.SelectedIndex;
		Options.Singleton.DefaultLDNetworkContent = _defaultNetworkLDContentComboBox.SelectedIndex;
		Options.Singleton.DefaultILNetworkContent = _defaultNetworkILContentComboBox.SelectedIndex;
		Options.Singleton.AfterInsertionSelectFBD = _afterInsertionSelectFBDComboBox.SelectedIndex;
		Options.Singleton.AfterInsertionSelectLD = _afterInsertionSelectLDComboBox.SelectedIndex;
		Options.Singleton.AfterInsertionSelectIL = _afterInsertionSelectILComboBox.SelectedIndex;
		Options.Singleton.PrintFitMethod = _fitMethodIconComboBox.SelectedIndex;
		Options.Singleton.PrintAvoidElementsCut = _avoidCutCheckBox.Checked;
		Options.Singleton.PrintMarkConnections = _markConnectionsCheckBox.Checked;
		Options.Singleton.ShowNetworkSeparators = _showNetworkSeparatorsCheckBox.Checked;
		Options.Singleton.EnableIL = _enableILCheckBox.Checked;
		return true;
	}

	private void fixedSizeCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		if (_fixedSizeCheckBox.Checked)
		{
			_editOperandSizesButton.Enabled = true;
		}
		else
		{
			_editOperandSizesButton.Enabled = false;
		}
	}

	private void _defaultNetworkFBDContentComboBox_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (_defaultNetworkFBDContentComboBox.SelectedIndex > 0)
		{
			_afterInsertionFBDLabel.Enabled = true;
			_afterInsertionSelectFBDComboBox.Enabled = true;
		}
		else
		{
			_afterInsertionFBDLabel.Enabled = false;
			_afterInsertionSelectFBDComboBox.Enabled = false;
		}
	}

	private void _defaultNetworkLDContentComboBox_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (_defaultNetworkLDContentComboBox.SelectedIndex > 0)
		{
			_afterInsertionLDLabel.Enabled = true;
			_afterInsertionSelectLDComboBox.Enabled = true;
		}
		else
		{
			_afterInsertionLDLabel.Enabled = false;
			_afterInsertionSelectLDComboBox.Enabled = false;
		}
	}

	private void _defaultNetworkILContentComboBox_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (_defaultNetworkILContentComboBox.SelectedIndex >= 0)
		{
			_afterInsertionILLabel.Enabled = true;
			_afterInsertionSelectILComboBox.Enabled = true;
		}
		else
		{
			_afterInsertionILLabel.Enabled = false;
			_afterInsertionSelectILComboBox.Enabled = false;
		}
	}

	private void _fitMethodIconComboBox_SelectedIndexChanged(object sender, EventArgs e)
	{
		if (_fitMethodIconComboBox.SelectedIndex == 0)
		{
			_avoidCutCheckBox.Enabled = true;
		}
		else
		{
			_avoidCutCheckBox.Enabled = false;
		}
		_markConnectionsCheckBox.Enabled = _avoidCutCheckBox.Enabled && _avoidCutCheckBox.Checked;
	}

	private void _avoidCutCheckBox_CheckedChanged(object sender, EventArgs e)
	{
		if (_avoidCutCheckBox.Checked)
		{
			_markConnectionsCheckBox.Enabled = true;
		}
		else
		{
			_markConnectionsCheckBox.Enabled = false;
		}
	}

	private void _fontButton_Click(object sender, EventArgs e)
	{
		string stFontName = Options.Singleton.Font;
		float fFontSize = Options.Singleton.FontSize;
		FontStyle fontStyle = FontStyle.Regular;
		_fontDialog.Font = CombineFont(stFontName, fFontSize, fontStyle);
		if (_fontDialog.ShowDialog(this) == DialogResult.OK)
		{
			SplitFont(_fontDialog.Font, out stFontName, out fFontSize, out fontStyle);
			if (!_fontDialog.Font.FontFamily.IsStyleAvailable(FontStyle.Regular))
			{
				string text = string.Format(Strings.WrongFont, stFontName);
				((IEngine)APEnvironment.Engine).MessageService.Error(text);
			}
			else
			{
				Options.Singleton.Font = stFontName;
				Options.Singleton.FontSize = fFontSize;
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

	private void _editOperandSizesButton_Click(object sender, EventArgs e)
	{
		OperandSizesDialog operandSizesDialog = new OperandSizesDialog();
		if (operandSizesDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) == DialogResult.OK)
		{
			Options.Singleton.OperandWidth = (int)operandSizesDialog.OperandWidth;
			Options.Singleton.OperandHeight = (int)operandSizesDialog.OperandHeight;
			Options.Singleton.OperandCommentHeight = (int)operandSizesDialog.OperandCommentHeight;
			Options.Singleton.SymbolCommentHeight = (int)operandSizesDialog.SymbolCommentHeight;
		}
	}
}
