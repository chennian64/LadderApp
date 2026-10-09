using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ColorAlphaControl : UserControl
{
	private bool _bInValueChanged;

	private int _value;

	private IContainer components;

	private NumericUpDown _numericUpDown;

	private SizeableColorAlphaTrackBar _ColorSlider;

	public int Value => _value;

	public event EventHandler<EventArgs> ValueChanged;

	public ColorAlphaControl()
	{
		InitializeComponent();
	}

	private void _ColorSlider__ValueChanged(object sender, EventArgs e)
	{
		_value = _ColorSlider.Value;
		if (!_bInValueChanged)
		{
			SetValueInControls();
		}
	}

	private void _numericUpDown_TextChanged(object sender, EventArgs e)
	{
		_value = (int)_numericUpDown.Value;
		if (!_bInValueChanged)
		{
			SetValueInControls();
		}
	}

	private void _numUpDown_ValueChanged(object sender, EventArgs e)
	{
		_value = (int)_numericUpDown.Value;
		if (!_bInValueChanged)
		{
			SetValueInControls();
		}
	}

	public void Initialize(Rectangle rect, object value, Color ParentColorValue)
	{
		_value = (int)value;
		_numericUpDown.Value = Convert.ToDecimal(value);
		base.Bounds = rect;
		_ColorSlider.InitializeValues(rect.Width - 50 - 4, value, 0, 255, ParentColorValue);
		_numericUpDown.Location = new Point(_ColorSlider.Location.X + _ColorSlider.Width + 2, 0);
	}

	private void RaiseValueChanged()
	{
		if (this.ValueChanged != null)
		{
			this.ValueChanged(this, EventArgs.Empty);
		}
	}

	private void SetValueInControls()
	{
		_bInValueChanged = true;
		_numericUpDown.Value = _value;
		_ColorSlider.Value = _value;
		RaiseValueChanged();
		_bInValueChanged = false;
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
		this._numericUpDown = new System.Windows.Forms.NumericUpDown();
		this._ColorSlider = new Inovance.InoPro.InoControls.SizeableColorAlphaTrackBar();
		this._numericUpDown.BeginInit();
		this._ColorSlider.BeginInit();
		base.SuspendLayout();
		this._numericUpDown.Location = new System.Drawing.Point(97, 0);
		int[] bits = new int[4] { 255, 0, 0, 0 };
		this._numericUpDown.Maximum = new decimal(bits);
		this._numericUpDown.Name = "_numericUpDown";
		this._numericUpDown.Size = new System.Drawing.Size(50, 20);
		this._numericUpDown.TabIndex = 0;
		this._numericUpDown.TextChanged += new System.EventHandler(_numericUpDown_TextChanged);
		this._numericUpDown.ValueChanged += new System.EventHandler(_numUpDown_ValueChanged);
		this._ColorSlider.BackgroundImageLayout = System.Windows.Forms.ImageLayout.Stretch;
		this._ColorSlider.Location = new System.Drawing.Point(2, 2);
		this._ColorSlider.Name = "_ColorSlider";
		this._ColorSlider.Size = new System.Drawing.Size(90, 16);
		this._ColorSlider.TabIndex = 1;
		this._ColorSlider.Value = 0;
		this._ColorSlider._ValueChanged += new System.EventHandler(_ColorSlider__ValueChanged);
		base.AutoScaleDimensions = new System.Drawing.SizeF(6f, 13f);
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._ColorSlider);
		base.Controls.Add(this._numericUpDown);
		base.Name = "ColorAlphaControl";
		base.Size = new System.Drawing.Size(150, 20);
		this._numericUpDown.EndInit();
		this._ColorSlider.EndInit();
		base.ResumeLayout(false);
	}
}
