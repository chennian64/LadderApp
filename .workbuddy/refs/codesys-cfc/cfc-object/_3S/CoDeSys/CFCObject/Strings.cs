using System.CodeDom.Compiler;
using System.ComponentModel;
using System.Diagnostics;
using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using System.Resources;
using System.Runtime.CompilerServices;

namespace _3S.CoDeSys.CFCObject;

[GeneratedCode("System.Resources.Tools.StronglyTypedResourceBuilder", "4.0.0.0")]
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
				resourceMan = new ResourceManager("_3S.CoDeSys.CFCObject.Strings", typeof(Strings).Assembly);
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

	internal static string CannotNegateTheInputOfASelector => ResourceManager.GetString("CannotNegateTheInputOfASelector", resourceCulture);

	internal static string CannotNegateTheOutputOfAComposer => ResourceManager.GetString("CannotNegateTheOutputOfAComposer", resourceCulture);

	internal static string ComposerNotSupportedForEnums => ResourceManager.GetString("ComposerNotSupportedForEnums", resourceCulture);

	internal static string ConnectionMarkInputAssistantCategory_Name => ResourceManager.GetString("ConnectionMarkInputAssistantCategory_Name", resourceCulture);

	internal static string ConnectionMarkInputAssistantItem_Comment => ResourceManager.GetString("ConnectionMarkInputAssistantItem_Comment", resourceCulture);

	internal static string ConnectionMarkPosition => ResourceManager.GetString("ConnectionMarkPosition", resourceCulture);

	internal static string ElementPosition => ResourceManager.GetString("ElementPosition", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheBox => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheBox", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheBox2 => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheBox2", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheJump => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheJump", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheOutput => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheOutput", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheReturn => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheReturn", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheSelector => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheSelector", resourceCulture);

	internal static string ExpressionExpectedAtTheInputOfTheSourceConnectionMark => ResourceManager.GetString("ExpressionExpectedAtTheInputOfTheSourceConnectionMark", resourceCulture);

	internal static string FactoryName => ResourceManager.GetString("FactoryName", resourceCulture);

	internal static string Functionblocks => ResourceManager.GetString("Functionblocks", resourceCulture);

	internal static string InputAlreadyDefinedByAParameter => ResourceManager.GetString("InputAlreadyDefinedByAParameter", resourceCulture);

	internal static string InputElement => ResourceManager.GetString("InputElement", resourceCulture);

	internal static string Instances => ResourceManager.GetString("Instances", resourceCulture);

	internal static string InvalidActionIdentifier => ResourceManager.GetString("InvalidActionIdentifier", resourceCulture);

	internal static string InvalidMethodIdentifier => ResourceManager.GetString("InvalidMethodIdentifier", resourceCulture);

	internal static string MultipleSourceConnectionMarksExisting => ResourceManager.GetString("MultipleSourceConnectionMarksExisting", resourceCulture);

	internal static string NotAnInstanceOf => ResourceManager.GetString("NotAnInstanceOf", resourceCulture);

	internal static string Page => ResourceManager.GetString("Page", resourceCulture);

	internal static string PageOrientedFactoryName => ResourceManager.GetString("PageOrientedFactoryName", resourceCulture);

	internal static string RefAssignNeedsLValue => ResourceManager.GetString("RefAssignNeedsLValue", resourceCulture);

	internal static string RefAssignNotSupported => ResourceManager.GetString("RefAssignNotSupported", resourceCulture);

	internal static string SelectorNotSupportedForEnums => ResourceManager.GetString("SelectorNotSupportedForEnums", resourceCulture);

	internal static string ShortCircuitingOperatorNotSupported => ResourceManager.GetString("ShortCircuitingOperatorNotSupported", resourceCulture);

	internal static string SourceConnectionMarkNotExisting => ResourceManager.GetString("SourceConnectionMarkNotExisting", resourceCulture);

	internal static string SuperOrThisExpected => ResourceManager.GetString("SuperOrThisExpected", resourceCulture);

	internal static string TooFewInputsForTheBox => ResourceManager.GetString("TooFewInputsForTheBox", resourceCulture);

	internal static string TooFewOutputsForTheBox => ResourceManager.GetString("TooFewOutputsForTheBox", resourceCulture);

	internal static string TooManyInputsForTheBox => ResourceManager.GetString("TooManyInputsForTheBox", resourceCulture);

	internal static string TooManyOutputsForTheBox => ResourceManager.GetString("TooManyOutputsForTheBox", resourceCulture);

	internal static string UnknownKindOfCall => ResourceManager.GetString("UnknownKindOfCall", resourceCulture);

	internal static string UnknownOperator => ResourceManager.GetString("UnknownOperator", resourceCulture);

	internal static string UnknownTypeForComposer => ResourceManager.GetString("UnknownTypeForComposer", resourceCulture);

	internal static string UnknownTypeForSelector => ResourceManager.GetString("UnknownTypeForSelector", resourceCulture);

	[SuppressMessage("Microsoft.Performance", "CA1811:AvoidUncalledPrivateCode")]
	internal Strings()
	{
	}
}
