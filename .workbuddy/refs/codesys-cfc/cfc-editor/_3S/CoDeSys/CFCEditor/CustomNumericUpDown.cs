using System.Windows.Forms;

namespace _3S.CoDeSys.CFCEditor;

public class CustomNumericUpDown : NumericUpDown
{
	public string AdditionalUnit { get; set; }

	public CustomNumericUpDown()
	{
	}

	public CustomNumericUpDown(string additionUnit)
	{
		AdditionalUnit = additionUnit;
	}

	protected override void UpdateEditText()
	{
		if (!string.IsNullOrEmpty(AdditionalUnit))
		{
			Text = base.Value + " " + AdditionalUnit;
		}
		else
		{
			base.UpdateEditText();
		}
	}
}
