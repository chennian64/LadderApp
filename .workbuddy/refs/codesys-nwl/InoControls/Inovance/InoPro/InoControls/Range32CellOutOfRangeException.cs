using System;

namespace Inovance.InoPro.InoControls;

internal class Range32CellOutOfRangeException : Exception
{
	private string _stMessage;

	public override string Message => _stMessage;

	public Range32CellOutOfRangeException(string stValue, long lMin, long lMax)
	{
		_stMessage = string.Format(Strings.Range32Cell_OutOfRangeException_Text, stValue, lMin, lMax);
	}
}
