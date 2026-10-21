using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal sealed class ScalingMeasuringForm : Form
{
	private IContainer components;

	private TextBox _tbDummyForScaleWithFixedSize100x20Under96dpi;

	private static SizeF _scalingFactors;

	private static bool _bScalingFactorsDetermined;

	internal static SizeF ScalingFactors
	{
		get
		{
			if (!_bScalingFactorsDetermined)
			{
				using (ScalingMeasuringForm scalingMeasuringForm = new ScalingMeasuringForm())
				{
					float num = (float)scalingMeasuringForm._tbDummyForScaleWithFixedSize100x20Under96dpi.Size.Width / 100f;
					float num2 = (float)scalingMeasuringForm._tbDummyForScaleWithFixedSize100x20Under96dpi.Size.Height / 20f;
					_scalingFactors = new SizeF(num, num2);
				}
				_bScalingFactorsDetermined = true;
			}
			return _scalingFactors;
		}
	}

	private ScalingMeasuringForm()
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

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.AlarmConfigurationEditors.Common.ScalingMeasuringForm));
		this._tbDummyForScaleWithFixedSize100x20Under96dpi = new System.Windows.Forms.TextBox();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._tbDummyForScaleWithFixedSize100x20Under96dpi, "_tbDummyForScaleWithFixedSize100x20Under96dpi");
		this._tbDummyForScaleWithFixedSize100x20Under96dpi.Name = "_tbDummyForScaleWithFixedSize100x20Under96dpi";
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._tbDummyForScaleWithFixedSize100x20Under96dpi);
		base.Name = "ScalingMeasuringForm";
		base.ResumeLayout(false);
		base.PerformLayout();
	}
}
