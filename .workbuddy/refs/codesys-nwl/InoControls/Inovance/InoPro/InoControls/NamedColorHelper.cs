using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

public static class NamedColorHelper
{
	public static object[] CreateNamedColor(Color c, string stCanonicalName, string stLocalizedName)
	{
		if (stCanonicalName == null)
		{
			throw new ArgumentNullException("stCanonicalName");
		}
		if (stLocalizedName == null)
		{
			stLocalizedName = stCanonicalName;
		}
		return new object[3] { c, stCanonicalName, stLocalizedName };
	}

	public static string GetCanonicalName(object[] namedColor)
	{
		if (!IsNamedColor(namedColor))
		{
			throw new ArgumentException("Does not represent a valid named color", "namedColor");
		}
		return (string)namedColor[1];
	}

	public static Color GetColor(object[] namedColor)
	{
		if (!IsNamedColor(namedColor))
		{
			throw new ArgumentException("Does not represent a valid named color", "namedColor");
		}
		return (Color)namedColor[0];
	}

	public static string GetLocalizedName(object[] namedColor)
	{
		if (!IsNamedColor(namedColor))
		{
			throw new ArgumentException("Does not represent a valid named color", "namedColor");
		}
		return (string)namedColor[2];
	}

	public static bool IsNamedColor(object candidate)
	{
		if (candidate == null)
		{
			return false;
		}
		if (!(candidate is object[] candidate2))
		{
			return false;
		}
		return IsNamedColor(candidate2);
	}

	public static bool IsNamedColor(object[] candidate)
	{
		if (candidate != null)
		{
			if (candidate.Length != 3)
			{
				return false;
			}
			if (!(candidate[0] is Color))
			{
				return false;
			}
			if (!(candidate[1] is string))
			{
				return false;
			}
			if (candidate[2] is string)
			{
				return true;
			}
		}
		return false;
	}

	public static void SetCanonicalName(object[] namedColor, string stName)
	{
		if (!IsNamedColor(namedColor))
		{
			throw new ArgumentException("Does not represent a valid named color", "namedColor");
		}
		if (stName == null)
		{
			throw new ArgumentNullException("stName");
		}
		namedColor[1] = stName;
	}

	public static void SetColor(object[] namedColor, Color color)
	{
		if (!IsNamedColor(namedColor))
		{
			throw new ArgumentException("Does not represent a valid named color", "namedColor");
		}
		namedColor[0] = color;
	}

	public static void SetLocalizedName(object[] namedColor, string stName)
	{
		if (!IsNamedColor(namedColor))
		{
			throw new ArgumentException("Does not represent a valid named color", "namedColor");
		}
		if (stName == null)
		{
			stName = GetCanonicalName(namedColor);
		}
		namedColor[2] = stName;
	}
}
