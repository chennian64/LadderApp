using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

public class OperandSizesDialog : Form
{
	private IContainer components;

	private Label _operandHeightLabel;

	private NumericUpDown _operandHeightNumeric;

	private NumericUpDown _symbolCommentHeightNumeric;

	private NumericUpDown _operandWidthNumeric;

	private Label _operandCommentHeightLabel;

	private Label _symbolCommentHeightLabel;

	private Label _operandWidthLabel;

	private NumericUpDown _operandCommentNumeric;

	private Button _btnOk;

	private Button _btnCancel;

	public decimal OperandWidth => _operandWidthNumeric.Value;

	public decimal OperandHeight => _operandHeightNumeric.Value;

	public decimal OperandCommentHeight => _operandCommentNumeric.Value;

	public decimal SymbolCommentHeight => _symbolCommentHeightNumeric.Value;

	public OperandSizesDialog()
	{
		InitializeComponent();
	}

	private void OperandSizesDialog_Load(object sender, EventArgs e)
	{
		_operandWidthNumeric.Value = Options.Singleton.OperandWidth;
		_operandHeightNumeric.Value = Options.Singleton.OperandHeight;
		_operandCommentNumeric.Value = Options.Singleton.OperandCommentHeight;
		_symbolCommentHeightNumeric.Value = Options.Singleton.SymbolCommentHeight;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.NWLEditor.OperandSizesDialog));
		this._operandHeightLabel = new System.Windows.Forms.Label();
		this._operandHeightNumeric = new System.Windows.Forms.NumericUpDown();
		this._symbolCommentHeightNumeric = new System.Windows.Forms.NumericUpDown();
		this._operandWidthNumeric = new System.Windows.Forms.NumericUpDown();
		this._operandCommentHeightLabel = new System.Windows.Forms.Label();
		this._symbolCommentHeightLabel = new System.Windows.Forms.Label();
		this._operandWidthLabel = new System.Windows.Forms.Label();
		this._operandCommentNumeric = new System.Windows.Forms.NumericUpDown();
		this._btnOk = new System.Windows.Forms.Button();
		this._btnCancel = new System.Windows.Forms.Button();
		((System.ComponentModel.ISupportInitialize)this._operandHeightNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._symbolCommentHeightNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._operandWidthNumeric).BeginInit();
		((System.ComponentModel.ISupportInitialize)this._operandCommentNumeric).BeginInit();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._operandHeightLabel, "_operandHeightLabel");
		this._operandHeightLabel.Name = "_operandHeightLabel";
		componentResourceManager.ApplyResources(this._operandHeightNumeric, "_operandHeightNumeric");
		this._operandHeightNumeric.Name = "_operandHeightNumeric";
		componentResourceManager.ApplyResources(this._symbolCommentHeightNumeric, "_symbolCommentHeightNumeric");
		this._symbolCommentHeightNumeric.Name = "_symbolCommentHeightNumeric";
		componentResourceManager.ApplyResources(this._operandWidthNumeric, "_operandWidthNumeric");
		this._operandWidthNumeric.Name = "_operandWidthNumeric";
		componentResourceManager.ApplyResources(this._operandCommentHeightLabel, "_operandCommentHeightLabel");
		this._operandCommentHeightLabel.Name = "_operandCommentHeightLabel";
		componentResourceManager.ApplyResources(this._symbolCommentHeightLabel, "_symbolCommentHeightLabel");
		this._symbolCommentHeightLabel.Name = "_symbolCommentHeightLabel";
		componentResourceManager.ApplyResources(this._operandWidthLabel, "_operandWidthLabel");
		this._operandWidthLabel.Name = "_operandWidthLabel";
		componentResourceManager.ApplyResources(this._operandCommentNumeric, "_operandCommentNumeric");
		this._operandCommentNumeric.Name = "_operandCommentNumeric";
		this._btnOk.DialogResult = System.Windows.Forms.DialogResult.OK;
		componentResourceManager.ApplyResources(this._btnOk, "_btnOk");
		this._btnOk.Name = "_btnOk";
		this._btnOk.UseVisualStyleBackColor = true;
		this._btnCancel.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._btnCancel, "_btnCancel");
		this._btnCancel.Name = "_btnCancel";
		this._btnCancel.UseVisualStyleBackColor = true;
		base.AcceptButton = this._btnOk;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._btnCancel;
		base.Controls.Add(this._btnOk);
		base.Controls.Add(this._btnCancel);
		base.Controls.Add(this._operandHeightLabel);
		base.Controls.Add(this._operandHeightNumeric);
		base.Controls.Add(this._symbolCommentHeightNumeric);
		base.Controls.Add(this._operandWidthNumeric);
		base.Controls.Add(this._operandCommentHeightLabel);
		base.Controls.Add(this._symbolCommentHeightLabel);
		base.Controls.Add(this._operandWidthLabel);
		base.Controls.Add(this._operandCommentNumeric);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "OperandSizesDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.Load += new System.EventHandler(OperandSizesDialog_Load);
		((System.ComponentModel.ISupportInitialize)this._operandHeightNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._symbolCommentHeightNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._operandWidthNumeric).EndInit();
		((System.ComponentModel.ISupportInitialize)this._operandCommentNumeric).EndInit();
		base.ResumeLayout(false);
	}
}
