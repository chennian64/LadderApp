using System;
using System.ComponentModel;
using Inovance.InoPro.InoControls.MessageBoxes;

namespace Inovance.InoPro.InoControls;

public class SetValueRangeTextBoxTreeTableViewEditor : TextBoxTreeTableViewEditor
{
	private static int _iMax;

	private static int _iMin;

	private static ITreeTableViewEditor s_textBox = new TextBoxTreeTableViewEditor();

	public new static ITreeTableViewEditor TextBox => s_textBox;

	public SetValueRangeTextBoxTreeTableViewEditor(string Range)
	{
		if (Range.Length == 0)
		{
			return;
		}
		char[] separator = new char[1] { ';' };
		string[] array = Range.Split(separator);
		if (array.Length != 2)
		{
			return;
		}
		string text = array[0];
		string text2 = array[1];
		char[] separator2 = new char[2] { ',', '.' };
		bool flag = false;
		if (text.Split(separator2).Length >= 2)
		{
			_iMin = 1;
			flag = true;
		}
		else
		{
			_iMin = int.Parse(text);
		}
		char[] separator3 = new char[2] { ',', '.' };
		if (text2.Split(separator3).Length >= 2)
		{
			_iMax = 100;
			flag = true;
		}
		else
		{
			_iMax = int.Parse(text2);
		}
		try
		{
			if (flag || _iMin == _iMax)
			{
				throw new WarningException(Strings.ElementAttributeError);
			}
		}
		catch (WarningException ex)
		{
			DisplayMessage.Warning(ex.Message);
		}
	}

	protected override object ConvertFromString(string stText, Type type)
	{
		if (stText != null)
		{
			TypeConverter converter = TypeDescriptor.GetConverter(type);
			if (converter != null && converter.CanConvertFrom(typeof(string)))
			{
				object value = converter.ConvertFromString(stText);
				long num = (long)converter.ConvertTo(value, typeof(long));
				if (num < _iMin || num > _iMax)
				{
					throw new Exception(Strings.InvalidInput_OutOfRange_Err);
				}
				return converter.ConvertFromString(stText);
			}
		}
		return null;
	}
}
