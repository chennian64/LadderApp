using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal class MetricsHelper
{
	private Graphics _gMeasure;

	private int _iStandardHeight;

	private int _iVariableOperandHeight;

	private int _iOtherOperandHeight;

	private int _iNetworkLabelWidth;

	public int StandardHeight => _iStandardHeight;

	public int NetworkLabelWidth => _iNetworkLabelWidth;

	public int VariableOperandHeight
	{
		get
		{
			return _iVariableOperandHeight;
		}
		set
		{
			_iVariableOperandHeight = value;
		}
	}

	public int OtherOperandHeight
	{
		get
		{
			return _iOtherOperandHeight;
		}
		set
		{
			_iOtherOperandHeight = value;
		}
	}

	public Graphics Graphics
	{
		get
		{
			return _gMeasure;
		}
		set
		{
			_gMeasure = value;
		}
	}

	public MetricsHelper(Graphics gMeasure, GfxCellAttributes attrs)
	{
		_gMeasure = gMeasure;
		Size size = GetSize("000000", attrs);
		_iStandardHeight = size.Height + 3;
		_iNetworkLabelWidth = size.Width + 4;
	}

	public Size GetSize(string stText, GfxCellAttributes attrs)
	{
		return new NWLTextCell
		{
			Text = stText,
			Attributes = attrs
		}.GetPreferredSize(_gMeasure);
	}

	public Size GetSize(AbstractNWLTextCell textLabel)
	{
		return textLabel.GetPreferredSize(_gMeasure);
	}

	public Size GetSize(AbstractNWLTextCell textLabel, int nWidth = -1)
	{
		return textLabel.GetPreferredSize(_gMeasure, nWidth);
	}

	public static bool IsNumber(string value)
	{
		return value.All(char.IsDigit);
	}
}
