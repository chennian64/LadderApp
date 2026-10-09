using System.CodeDom.Compiler;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.Resources;
using System.Runtime.CompilerServices;

namespace Inovance.InoPro.InoControls;

[GeneratedCode("System.Resources.Tools.StronglyTypedResourceBuilder", "16.0.0.0")]
[DebuggerNonUserCode]
[CompilerGenerated]
internal class Strings
{
	private static ResourceManager resourceMan;

	private static CultureInfo resourceCulture;

	[EditorBrowsable(EditorBrowsableState.Advanced)]
	internal static ResourceManager ResourceManager
	{
		get
		{
			if (resourceMan == null)
			{
				resourceMan = new ResourceManager("Inovance.InoPro.InoControls.Strings", typeof(Strings).Assembly);
			}
			return resourceMan;
		}
	}

	[EditorBrowsable(EditorBrowsableState.Advanced)]
	internal static CultureInfo Culture
	{
		get
		{
			return resourceCulture;
		}
		set
		{
			resourceCulture = value;
		}
	}

	internal static string Color_Empty => ResourceManager.GetString("Color_Empty", resourceCulture);

	internal static string DropDown_StyleValue => ResourceManager.GetString("DropDown_StyleValue", resourceCulture);

	internal static string ElementAttributeError => ResourceManager.GetString("ElementAttributeError", resourceCulture);

	internal static string IntellisenseView_FilterName_All => ResourceManager.GetString("IntellisenseView_FilterName_All", resourceCulture);

	internal static string InvalidInput_OutOfRange_Err => ResourceManager.GetString("InvalidInput_OutOfRange_Err", resourceCulture);

	internal static string MagnifierCannotBeDisplayed => ResourceManager.GetString("MagnifierCannotBeDisplayed", resourceCulture);

	internal static string PasteDefault => ResourceManager.GetString("PasteDefault", resourceCulture);

	internal static string PasteRead => ResourceManager.GetString("PasteRead", resourceCulture);

	internal static string PasteReadWrite => ResourceManager.GetString("PasteReadWrite", resourceCulture);

	internal static string PasteWrite => ResourceManager.GetString("PasteWrite", resourceCulture);

	internal static string PropertyControl_Property => ResourceManager.GetString("PropertyControl_Property", resourceCulture);

	internal static string PropertyControl_Show_AllCategories => ResourceManager.GetString("PropertyControl_Show_AllCategories", resourceCulture);

	internal static string PropertyControl_Value => ResourceManager.GetString("PropertyControl_Value", resourceCulture);

	internal static string Range32Cell_OutOfRangeException_Text => ResourceManager.GetString("Range32Cell_OutOfRangeException_Text", resourceCulture);

	internal static string TextCannotBeModified => ResourceManager.GetString("TextCannotBeModified", resourceCulture);

	internal Strings()
	{
	}
}
