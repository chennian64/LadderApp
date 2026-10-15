using System;
using System.ComponentModel;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.CFCEditor;

public class ForceValueDialog : Form
{
	private string _stExpression;

	private IType _type;

	private string _stForcedValue;

	private bool _bIsEnum;

	private Guid _application;

	private TextBox _prepareValueTextBox;

	private ComboBox _prepareValueComboBox;

	private static IType s_stringType;

	private static IType s_boolType;

	private IContainer components;

	private Button _btnCancel;

	private Button _btnOK;

	private TextBox _typeTextBox;

	private Label _typeLabel;

	private TextBox _expressionTextBox;

	private Label _expressionLabel;

	private GroupBox _groupBox;

	private RadioButton _removePreparationRadioButton;

	private RadioButton _prepareValueRadioButton;

	private Panel _panelPrepareValue;

	private static IType StringType
	{
		get
		{
			if (s_stringType == null)
			{
				IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner("STRING", false, false, false, false);
				s_stringType = (IType)(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val).ParseTypeDeclaration();
			}
			return s_stringType;
		}
	}

	private static IType BoolType
	{
		get
		{
			if (s_boolType == null)
			{
				IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner("BOOL", false, false, false, false);
				s_boolType = (IType)(object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val).ParseTypeDeclaration();
			}
			return s_boolType;
		}
	}

	public string ForcedValue => _stForcedValue;

	public bool RemovePreparation => _removePreparationRadioButton.Checked;

	public ForceValueDialog()
	{
		InitializeComponent();
		_prepareValueComboBox = new ComboBox();
		_prepareValueTextBox = new TextBox();
	}

	public void Initialize(string stExpression, IType type, string forcedValue, Guid application)
	{
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Invalid comparison between Unknown and I4
		if (stExpression == null)
		{
			throw new ArgumentNullException("stExpression");
		}
		if (type == null)
		{
			throw new ArgumentNullException("type");
		}
		_stExpression = stExpression;
		_type = type;
		_application = application;
		_stForcedValue = forcedValue;
		_bIsEnum = (int)_type.Class == 25;
	}

	private void OnLoad(object sender, EventArgs e)
	{
		_expressionTextBox.Text = _stExpression;
		_typeTextBox.Text = ((object)_type)?.ToString() ?? "?";
		if (_bIsEnum && LoadEnumValuesToComboBoxControl(_prepareValueComboBox, _type, _application))
		{
			_panelPrepareValue.Controls.Add(_prepareValueComboBox);
			_prepareValueComboBox.SelectedItem = _prepareValueComboBox.Items[0];
			_prepareValueComboBox.DropDownStyle = ComboBoxStyle.DropDown;
			_prepareValueComboBox.Width = _panelPrepareValue.Width;
		}
		else
		{
			_panelPrepareValue.Controls.Add(_prepareValueTextBox);
			_prepareValueTextBox.Width = _panelPrepareValue.Width;
			_prepareValueTextBox.Text = _stForcedValue;
			_bIsEnum = false;
		}
		_prepareValueRadioButton.Checked = true;
		if (_bIsEnum)
		{
			_prepareValueComboBox.Select();
		}
		else
		{
			_prepareValueTextBox.Select();
		}
	}

	private bool LoadEnumValuesToComboBoxControl(ComboBox control, IType ctype, Guid application)
	{
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		if (control != null && ctype != null)
		{
			try
			{
				ICompileContext compileContext = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetCompileContext(application);
				if (compileContext != null)
				{
					IScope val = compileContext.CreateGlobalIScope();
					if (val != null)
					{
						ISignature val2 = null;
						if (typeof(IEnumType2).IsAssignableFrom(((object)ctype).GetType()))
						{
							val2 = val[((IEnumType2)ctype).SignatureId];
						}
						else
						{
							ISignature[] array = val.FindSignature(((IEnumType)ctype).Name);
							if (array != null && array.Length == 1)
							{
								val2 = array[0];
							}
						}
						if (val2 != null)
						{
							IVariable[] constant = val2.Constant;
							foreach (IVariable val3 in constant)
							{
								if (!string.IsNullOrEmpty(val3.OrgName))
								{
									control.Items.Add(val3.OrgName);
								}
								else
								{
									control.Items.Add(val3.Name);
								}
							}
							return true;
						}
					}
				}
			}
			catch
			{
			}
		}
		return false;
	}

	private void OnOKClick(object sender, EventArgs e)
	{
		//IL_014d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0154: Invalid comparison between Unknown and I4
		//IL_022e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0234: Invalid comparison between Unknown and I4
		//IL_023f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0245: Invalid comparison between Unknown and I4
		//IL_0250: Unknown result type (might be due to invalid IL or missing references)
		//IL_0257: Invalid comparison between Unknown and I4
		//IL_0262: Unknown result type (might be due to invalid IL or missing references)
		//IL_0268: Invalid comparison between Unknown and I4
		//IL_0273: Unknown result type (might be due to invalid IL or missing references)
		//IL_034e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0355: Invalid comparison between Unknown and I4
		if (_prepareValueRadioButton.Checked)
		{
			try
			{
				IConverterFromIEC converterFromIEC = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterFromIEC();
				IType type = _type;
				ICompiledType val = (ICompiledType)(object)((type is ICompiledType) ? type : null);
				if (val != null)
				{
					object obj = default(object);
					TypeClass val2 = default(TypeClass);
					if (_bIsEnum && _prepareValueComboBox.Text != null)
					{
						string text = _prepareValueComboBox.Text.Trim();
						if (decimal.TryParse(text, out var _))
						{
							APEnvironment.MonitoringUtilities.CheckValidValue(val.BaseType, text, _application);
							converterFromIEC.GetLiteralValue(_prepareValueComboBox.Text.Trim(), ref obj, ref val2);
							((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ConvertToRaw(obj, _type, Guid.Empty, (ByteOrder)0);
							_stForcedValue = text;
						}
						else
						{
							APEnvironment.MonitoringUtilities.CheckValidValue(val, text, _application);
							_stForcedValue = text;
						}
					}
					else
					{
						APEnvironment.MonitoringUtilities.CheckValidValue(val, _prepareValueTextBox.Text.Trim(), _application);
						converterFromIEC.GetLiteralValue(_prepareValueTextBox.Text, ref obj, ref val2);
						((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ConvertToRaw(obj, _type, Guid.Empty, (ByteOrder)0);
						_stForcedValue = _prepareValueTextBox.Text;
					}
				}
			}
			catch (Exception ex)
			{
				bool flag = true;
				if (!(ex is OverflowException))
				{
					if ((int)_type.Class == 28)
					{
						try
						{
							IConverterFromIEC converterFromIEC2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterFromIEC();
							object obj2 = default(object);
							TypeClass val3 = default(TypeClass);
							if (_bIsEnum)
							{
								converterFromIEC2.GetLiteralValue("'" + _prepareValueComboBox.Text + "'", ref obj2, ref val3);
								((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ConvertToRaw(obj2, StringType, Guid.Empty, (ByteOrder)0);
								_stForcedValue = _prepareValueComboBox.Text;
							}
							else
							{
								converterFromIEC2.GetLiteralValue("'" + _prepareValueTextBox.Text + "'", ref obj2, ref val3);
								((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ConvertToRaw(obj2, StringType, Guid.Empty, (ByteOrder)0);
								_stForcedValue = "'" + _prepareValueTextBox.Text + "'";
							}
							flag = false;
						}
						catch
						{
						}
					}
					else if ((int)_type.Class != 6 && (int)_type.Class != 7 && (int)_type.Class != 9 && (int)_type.Class != 8)
					{
						if ((int)_type.Class == 0 && (_prepareValueTextBox.Text.Trim() == "0" || _prepareValueTextBox.Text.Trim() == "1"))
						{
							try
							{
								object obj4 = default(object);
								TypeClass val4 = default(TypeClass);
								((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterFromIEC().GetLiteralValue((_prepareValueTextBox.Text.Trim() == "1") ? "TRUE" : "FALSE", ref obj4, ref val4);
								((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ConvertToRaw(obj4, BoolType, Guid.Empty, (ByteOrder)0);
								_stForcedValue = ((_prepareValueTextBox.Text.Trim() == "1") ? "TRUE" : "FALSE");
								flag = false;
							}
							catch
							{
							}
						}
						else if ((int)_type.Class == 16 && _prepareValueTextBox.Text.IndexOf('\'') == -1)
						{
							try
							{
								object obj6 = default(object);
								TypeClass val5 = default(TypeClass);
								((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetConverterFromIEC().GetLiteralValue("'" + _prepareValueTextBox.Text + "'", ref obj6, ref val5);
								((ILanguageModelManager21)APEnvironment.LanguageModelMgr).ConvertToRaw(obj6, StringType, Guid.Empty, (ByteOrder)0);
								_stForcedValue = "'" + _prepareValueTextBox.Text + "'";
								flag = false;
							}
							catch
							{
							}
						}
					}
				}
				if (flag)
				{
					string text2 = ((!_bIsEnum || _prepareValueComboBox.Text == null) ? string.Format(Strings.IncompatibleValue, _prepareValueTextBox.Text, ((object)_type).ToString()) : string.Format(Strings.IncompatibleValue, _prepareValueComboBox.Text, ((object)_type).ToString()));
					((IEngine)APEnvironment.Engine).MessageService.Error(text2);
					base.DialogResult = DialogResult.None;
					if (_bIsEnum)
					{
						_prepareValueComboBox.Select();
					}
					else
					{
						_prepareValueTextBox.Select();
					}
					return;
				}
			}
		}
		else
		{
			_stForcedValue = null;
		}
		base.DialogResult = DialogResult.OK;
		Close();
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.ForceValueDialog));
		this._btnCancel = new System.Windows.Forms.Button();
		this._btnOK = new System.Windows.Forms.Button();
		this._typeTextBox = new System.Windows.Forms.TextBox();
		this._typeLabel = new System.Windows.Forms.Label();
		this._expressionTextBox = new System.Windows.Forms.TextBox();
		this._expressionLabel = new System.Windows.Forms.Label();
		this._groupBox = new System.Windows.Forms.GroupBox();
		this._removePreparationRadioButton = new System.Windows.Forms.RadioButton();
		this._prepareValueRadioButton = new System.Windows.Forms.RadioButton();
		this._panelPrepareValue = new System.Windows.Forms.Panel();
		this._groupBox.SuspendLayout();
		base.SuspendLayout();
		this._btnCancel.DialogResult = System.Windows.Forms.DialogResult.Cancel;
		componentResourceManager.ApplyResources(this._btnCancel, "_btnCancel");
		this._btnCancel.Name = "_btnCancel";
		this._btnCancel.UseVisualStyleBackColor = true;
		componentResourceManager.ApplyResources(this._btnOK, "_btnOK");
		this._btnOK.Name = "_btnOK";
		this._btnOK.UseVisualStyleBackColor = true;
		this._btnOK.Click += new System.EventHandler(OnOKClick);
		componentResourceManager.ApplyResources(this._typeTextBox, "_typeTextBox");
		this._typeTextBox.Name = "_typeTextBox";
		this._typeTextBox.ReadOnly = true;
		componentResourceManager.ApplyResources(this._typeLabel, "_typeLabel");
		this._typeLabel.Name = "_typeLabel";
		componentResourceManager.ApplyResources(this._expressionTextBox, "_expressionTextBox");
		this._expressionTextBox.Name = "_expressionTextBox";
		this._expressionTextBox.ReadOnly = true;
		componentResourceManager.ApplyResources(this._expressionLabel, "_expressionLabel");
		this._expressionLabel.Name = "_expressionLabel";
		this._groupBox.Controls.Add(this._removePreparationRadioButton);
		this._groupBox.Controls.Add(this._prepareValueRadioButton);
		this._groupBox.Controls.Add(this._panelPrepareValue);
		componentResourceManager.ApplyResources(this._groupBox, "_groupBox");
		this._groupBox.Name = "_groupBox";
		this._groupBox.TabStop = false;
		componentResourceManager.ApplyResources(this._removePreparationRadioButton, "_removePreparationRadioButton");
		this._removePreparationRadioButton.Name = "_removePreparationRadioButton";
		componentResourceManager.ApplyResources(this._prepareValueRadioButton, "_prepareValueRadioButton");
		this._prepareValueRadioButton.Name = "_prepareValueRadioButton";
		componentResourceManager.ApplyResources(this._panelPrepareValue, "_panelPrepareValue");
		this._panelPrepareValue.Name = "_panelPrepareValue";
		base.AcceptButton = this._btnOK;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.CancelButton = this._btnCancel;
		base.Controls.Add(this._groupBox);
		base.Controls.Add(this._typeTextBox);
		base.Controls.Add(this._typeLabel);
		base.Controls.Add(this._expressionTextBox);
		base.Controls.Add(this._expressionLabel);
		base.Controls.Add(this._btnOK);
		base.Controls.Add(this._btnCancel);
		base.FormBorderStyle = System.Windows.Forms.FormBorderStyle.FixedDialog;
		base.MaximizeBox = false;
		base.MinimizeBox = false;
		base.Name = "ForceValueDialog";
		base.ShowIcon = false;
		base.ShowInTaskbar = false;
		base.Load += new System.EventHandler(OnLoad);
		this._groupBox.ResumeLayout(false);
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
