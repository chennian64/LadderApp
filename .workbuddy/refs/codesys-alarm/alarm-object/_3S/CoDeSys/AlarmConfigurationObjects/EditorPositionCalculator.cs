using System;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{F6838BCD-CAE1-4578-823F-8CE0B12BD9C2}")]
internal sealed class EditorPositionCalculator : IEditorPositionCalculator2, IEditorPositionCalculator
{
	private const byte MAX_COLUMNS_PER_ROW = 31;

	public EditorPosition CalculateEditorPosition(EmbeddedSubelement offset, int iRowIdentifier, byte byCol)
	{
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		if (31 < byCol)
		{
			throw new ArgumentException(string.Format(Strings.InvalidColumnIndex_Error, byCol, (byte)31));
		}
		return (EditorPosition)((((long)iRowIdentifier << 16) & 0xFFFFFFFFFFFFL) | ((long)offset << 13) | (long)((ulong)byCol << 8));
	}

	public bool DetermineEditorPosition(EditorPosition position, out EmbeddedSubelement offset, out int iRowIdentifier, out byte byCol)
	{
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		int iRowIdentifierMajor = -1;
		int iRowIdentifierMinor = -1;
		bool result = DetermineEditorPosition(position, out offset, out iRowIdentifierMajor, out iRowIdentifierMinor, out byCol);
		iRowIdentifier = CombineRows(iRowIdentifierMajor, iRowIdentifierMinor);
		return result;
	}

	public bool DetermineEditorPosition(EditorPosition position, out EmbeddedSubelement offset, out int iRowIdentifierMajor, out int iRowIdentifierMinor, out byte byCol)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Expected I8, but got Unknown
		bool result = false;
		offset = (EmbeddedSubelement)0;
		iRowIdentifierMajor = -1;
		iRowIdentifierMinor = -1;
		byCol = byte.MaxValue;
		long num = (long)position;
		int num2 = (int)((num & 0xE000) >> 13);
		if (num2 != 0)
		{
			result = true;
			offset = (EmbeddedSubelement)num2;
			int iCombinedRow = (int)((num & 0xFFFFFFFF0000L) >> 16);
			SplitRows(iCombinedRow, out iRowIdentifierMajor, out iRowIdentifierMinor);
			byCol = (byte)((num & 0x1F00) >> 8);
		}
		return result;
	}

	public int CombineRows(int iIndexMajor, int iIndexMinor)
	{
		return (iIndexMajor << 16) | (iIndexMinor & 0xFFFF);
	}

	private void SplitRows(int iCombinedRow, out int iIndexMajor, out int iIndexMinor)
	{
		iIndexMinor = iCombinedRow & 0xFFFF;
		iIndexMajor = (int)((iCombinedRow & 0xFFFF0000u) >> 16);
	}
}
