#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.PInvoke;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class NullableColorEditableDiffNode : EditableDiffNode
{
	internal NullableColorEditableDiffNode(INullableColor nullableColor, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
		: base(nullableColor, eConfigurationEntry, assignmentDescription, null)
	{
		if (nullableColor != null)
		{
			_icon = MakeCompletelyFilledIcon(nullableColor.Color, 16);
		}
	}

	public override bool EqualsFlat(IDiffGenericNode other)
	{
		if (!(other is NullableColorEditableDiffNode nullableColorEditableDiffNode))
		{
			return false;
		}
		object value = _value;
		INullableColor val = (INullableColor)((value is INullableColor) ? value : null);
		object value2 = nullableColorEditableDiffNode._value;
		INullableColor val2 = (INullableColor)((value2 is INullableColor) ? value2 : null);
		if (val == null && val2 == null)
		{
			return true;
		}
		if (val != null && val2 != null)
		{
			return val.Color.Equals(val2.Color);
		}
		return false;
	}

	public override string GetString()
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		if (_value == null)
		{
			return string.Empty;
		}
		if (_value is INullableColor)
		{
			return ((INullableColor)_value).Color.ToString();
		}
		Debug.Assert(condition: false, "NullableColorEditableDiffNode with wrong value used");
		return "???";
	}

	internal static Icon MakeCompletelyFilledIcon(Color color, int iSize)
	{
		Icon result = null;
		using (Bitmap bitmap = new Bitmap(iSize, iSize))
		{
			using (Graphics graphics = Graphics.FromImage(bitmap))
			{
				graphics.InterpolationMode = InterpolationMode.HighQualityBicubic;
				using (Brush brush = new SolidBrush(color))
				{
					graphics.FillRectangle(brush, 0, 0, iSize, iSize);
				}
				using (Pen pen = new Pen(Color.Black))
				{
					graphics.DrawRectangle(pen, 0, 0, iSize - 1, iSize - 1);
				}
				graphics.Flush();
			}
			IntPtr hicon = bitmap.GetHicon();
			if (IntPtr.Zero != hicon)
			{
				Icon icon = Icon.FromHandle(hicon);
				result = (Icon)icon.Clone();
				User32.DestroyIcon(hicon);
				icon.Dispose();
			}
		}
		return result;
	}
}
