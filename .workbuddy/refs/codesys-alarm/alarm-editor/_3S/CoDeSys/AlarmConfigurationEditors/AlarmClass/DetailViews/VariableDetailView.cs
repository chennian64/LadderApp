using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using System.Windows.Forms.Layout;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews;

public class VariableDetailView : UserControl
{
	private class VariableDetailViewLayoutEngine : LayoutEngine
	{
		private float _fScaleFactorX;

		private float _fScaleFactorY;

		internal VariableDetailViewLayoutEngine()
		{
			SizeF scalingFactors = ScalingMeasuringForm.ScalingFactors;
			_fScaleFactorX = scalingFactors.Width;
			_fScaleFactorY = scalingFactors.Height;
		}

		private int ScaleHorizontally(int iWidth)
		{
			return (int)((float)iWidth * _fScaleFactorX);
		}

		private int ScaleVertically(int iHeight)
		{
			return (int)((float)iHeight * _fScaleFactorY);
		}

		public override bool Layout(object container, LayoutEventArgs layoutEventArgs)
		{
			VariableDetailView obj = (VariableDetailView)container;
			int num = ScaleHorizontally(60);
			int num2 = ScaleHorizontally(5);
			int num3 = ScaleHorizontally(5);
			int num4 = ScaleHorizontally(20);
			int num5 = (obj.Width - num - num3 - num4 - ScaleHorizontally(2) * num2) / 2;
			int num6 = num;
			Rectangle bounds = obj._LValueControl.Bounds;
			bounds.Width = num5;
			bounds.X = num6;
			bounds.Height = ScaleVertically(25);
			obj._LValueControl.SetBounds(bounds);
			num6 += num5 + num2;
			bounds = obj._lbAssignOp.Bounds;
			bounds.Width = num4;
			bounds.X = num6;
			obj._lbAssignOp.Bounds = bounds;
			num6 += num4 + num2;
			bounds = obj._RValueControl.Bounds;
			bounds.Width = num5;
			bounds.X = num6;
			bounds.Height = ScaleVertically(25);
			obj._RValueControl.SetBounds(bounds);
			return false;
		}
	}

	private IAlarmClassObjectEditorViewListener _alarmClassObjectEditorViewListener;

	private bool _bFromController;

	private ToolTip _toolTip;

	private Label _lbVariable;

	private Label _lbAssignOp;

	private SingleLineIECTextEditorControl _LValueControl;

	private SingleLineIECTextEditorControl _RValueControl;

	private IContainer components;

	private VariableDetailViewLayoutEngine _layoutEngine;

	internal SingleLineIECTextEditorControl TextBoxLValue => _LValueControl;

	internal SingleLineIECTextEditorControl TextBoxRValue => _RValueControl;

	internal IAlarmClassObjectEditorViewListener AlarmClassObjectEditorViewListener
	{
		set
		{
			_alarmClassObjectEditorViewListener = value;
		}
	}

	public override LayoutEngine LayoutEngine
	{
		get
		{
			if (_layoutEngine == null)
			{
				_layoutEngine = new VariableDetailViewLayoutEngine();
			}
			return _layoutEngine;
		}
	}

	public VariableDetailView()
	{
		InitializeComponent();
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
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
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.DetailViews.VariableDetailView));
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._lbVariable = new System.Windows.Forms.Label();
		this._lbAssignOp = new System.Windows.Forms.Label();
		this._LValueControl = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		this._RValueControl = new _3S.CoDeSys.AlarmConfigurationEditors.Common.SingleLineIECTextEditorControl();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._lbVariable, "_lbVariable");
		this._lbVariable.Name = "_lbVariable";
		componentResourceManager.ApplyResources(this._lbAssignOp, "_lbAssignOp");
		this._lbAssignOp.Name = "_lbAssignOp";
		componentResourceManager.ApplyResources(this._LValueControl, "_LValueControl");
		this._LValueControl.Name = "_LValueControl";
		componentResourceManager.ApplyResources(this._RValueControl, "_RValueControl");
		this._RValueControl.Name = "_RValueControl";
		componentResourceManager.ApplyResources(this, "$this");
		base.Controls.Add(this._RValueControl);
		base.Controls.Add(this._LValueControl);
		base.Controls.Add(this._lbAssignOp);
		base.Controls.Add(this._lbVariable);
		base.Name = "VariableDetailView";
		base.ResumeLayout(false);
		base.PerformLayout();
	}

	internal void InitializeIntellisense(int iProjectHandle, Guid applObjectGuid, IInputAssistantCategory[] inputAssistantCategoriesLValue, IInputAssistantCategory[] inputAssistantCategoriesRValue, IInputAssistantCategory[] intellisenseCategories, IAlarmObjectEditorModelListener alarmObjectEditorModelListener)
	{
		_LValueControl.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategoriesLValue, intellisenseCategories, alarmObjectEditorModelListener);
		_RValueControl.InitializeIntellisense(iProjectHandle, applObjectGuid, inputAssistantCategoriesRValue, intellisenseCategories, alarmObjectEditorModelListener);
		_LValueControl.AttachEventHandler(_tbLValue_TextChanged);
		_RValueControl.AttachEventHandler(_tbRValue_TextChanged);
	}

	private void _tbLValue_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.LValueChanged(_LValueControl.Text);
		}
	}

	private void _tbRValue_TextChanged(object sender, EventArgs e)
	{
		if (!_bFromController)
		{
			_alarmClassObjectEditorViewListener.RValueChanged(_RValueControl.Text);
		}
	}

	internal void LValueChanged(string stLValue)
	{
		_bFromController = true;
		try
		{
			_LValueControl.Text = stLValue;
		}
		finally
		{
			_bFromController = false;
		}
	}

	internal void RValueChanged(string stRValue)
	{
		_bFromController = true;
		try
		{
			_RValueControl.Text = stRValue;
		}
		finally
		{
			_bFromController = false;
		}
	}
}
