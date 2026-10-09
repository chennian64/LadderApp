using System.Diagnostics.CodeAnalysis;

namespace _3S.CoDeSys.NWLEditor;

public static class SafetyTypes
{
	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stBOOL = "BOOL";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFEBOOL = "SAFEBOOL";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stBYTE = "BYTE";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFEBYTE = "SAFEBYTE";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stWORD = "WORD";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFEWORD = "SAFEWORD";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stDWORD = "DWORD";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFEDWORD = "SAFEDWORD";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stINT = "INT";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFEINT = "SAFEINT";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stTIME = "TIME";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFETIME = "SAFETIME";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stDINT = "DINT";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stSAFEDINT = "SAFEDINT";

	[SuppressMessage("AP.Naming", "PublicConstantStaticFieldName", Justification = "CDS-29517 (not fixed now, because test code might break)")]
	public static readonly string stILLEGAL = "ILLEGAL";
}
