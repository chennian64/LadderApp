using System;
using System.Collections.Generic;
using System.Text;
using System.Text.RegularExpressions;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

public abstract class AlarmConfigurationChildObject : GenericObject2
{
	protected IMetaObject _metaObject;

	private LocalUniqueIdGenerator _idGen = new LocalUniqueIdGenerator();

	private IEditorPositionCalculator _editorPositionCalculator;

	public IMetaObject MetaObject
	{
		get
		{
			return _metaObject;
		}
		set
		{
			_metaObject = value;
		}
	}

	public virtual bool CanRename => true;

	public virtual IEmbeddedObject[] EmbeddedObjects => null;

	public virtual IUniqueIdGenerator UniqueIdGenerator => (IUniqueIdGenerator)(object)_idGen;

	private IEditorPositionCalculator EditorPositionCalculator
	{
		get
		{
			if (_editorPositionCalculator == null)
			{
				_editorPositionCalculator = (IEditorPositionCalculator)(object)new EditorPositionCalculator();
			}
			return _editorPositionCalculator;
		}
	}

	public virtual bool CheckName(string stName)
	{
		return IsValidObjectName(stName);
	}

	public void HandleRenamed()
	{
	}

	public virtual string GetPositionText(long nPosition)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_00da: Unknown result type (might be due to invalid IL or missing references)
		//IL_00de: Invalid comparison between Unknown and I8
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Expected I4, but got Unknown
		//IL_01a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ad: Invalid comparison between Unknown and I8
		//IL_00e3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00eb: Invalid comparison between Unknown and I8
		//IL_006f: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b9: Invalid comparison between Unknown and I8
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_011e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0122: Unknown result type (might be due to invalid IL or missing references)
		//IL_0123: Unknown result type (might be due to invalid IL or missing references)
		//IL_0127: Invalid comparison between Unknown and I8
		EditorPosition val = (EditorPosition)(nPosition & 0xFF);
		StringBuilder stringBuilder = new StringBuilder();
		EmbeddedSubelement val2 = (EmbeddedSubelement)0;
		int iRowIdentifier = 0;
		byte b = 0;
		if (EditorPositionCalculator.DetermineEditorPosition((EditorPosition)nPosition, ref val2, ref iRowIdentifier, ref b))
		{
			string text = null;
			switch (val2 - 1)
			{
			case 0:
				text = Strings.PositionTextSubelementAlarmNotificationActions_Text;
				break;
			case 1:
				text = Strings.PositionTextSubelementDisplayOptions_Text;
				break;
			case 2:
				text = Strings.PositionTextSubelementAlarms_Text;
				break;
			case 3:
				text = string.Format(Strings.PositionTextOfNotificationAction_Text, Strings.PositionTextSubelementAdditionalParameterStructure_Text, (int)val + 1);
				val = (EditorPosition)(val & -256);
				break;
			default:
				text = ((object)(EmbeddedSubelement)(ref val2)).ToString();
				break;
			}
			string arg = RowIdentifierToString(iRowIdentifier, val2);
			stringBuilder.Append(string.Format(Strings.PositionTextRowColumn_Text, arg, 1 + b, text));
			if ((int)val == 0)
			{
				return stringBuilder.ToString();
			}
			stringBuilder.Append(", ");
		}
		string text2 = null;
		if ((long)val <= 127L)
		{
			_003F val3 = val - 1;
			if ((long)val3 <= 9L)
			{
				switch ((uint)val3)
				{
				case 0u:
					goto IL_01c3;
				case 1u:
					goto IL_01cf;
				case 2u:
					goto IL_01db;
				case 3u:
					goto IL_01e7;
				case 4u:
					goto IL_01f3;
				case 5u:
					goto IL_01ff;
				case 6u:
					goto IL_020b;
				case 7u:
					goto IL_0217;
				case 8u:
					goto IL_0223;
				case 9u:
					goto IL_022c;
				}
			}
			_003F val4 = val - 101;
			if ((long)val4 > 26L)
			{
				goto IL_0298;
			}
			switch ((uint)val4)
			{
			case 0u:
				break;
			case 1u:
			case 2u:
			case 4u:
			case 8u:
			case 12u:
			case 18u:
			case 24u:
				goto IL_023e;
			case 3u:
			case 6u:
			case 10u:
				goto IL_0247;
			case 14u:
			case 20u:
				goto IL_0250;
			case 16u:
			case 22u:
				goto IL_0259;
			case 5u:
			case 9u:
			case 13u:
			case 15u:
			case 19u:
			case 21u:
				goto IL_0262;
			case 7u:
			case 11u:
			case 17u:
			case 23u:
				goto IL_026b;
			case 25u:
				goto IL_0274;
			case 26u:
				goto IL_027d;
			default:
				goto IL_0298;
			}
			text2 = Strings.PositionTextAlarmGroupDeactivation_Text;
		}
		else if ((long)val != 192)
		{
			if ((long)val != 193)
			{
				goto IL_0298;
			}
			text2 = Strings.PositionTextMaxFileSize_Text;
		}
		else
		{
			text2 = Strings.PositionTextMaxRowCount_Text;
		}
		goto IL_02a5;
		IL_020b:
		text2 = Strings.PositionTextExecuteNotifiableParameters_Text;
		goto IL_02a5;
		IL_0298:
		text2 = _metaObject.Name;
		goto IL_02a5;
		IL_02a5:
		if (!string.IsNullOrEmpty(text2))
		{
			stringBuilder.Append(text2);
		}
		return stringBuilder.ToString();
		IL_027d:
		text2 = Strings.PositionTextTextList_Text;
		goto IL_02a5;
		IL_0274:
		text2 = Strings.PositionTextAlarmGroupAlarmStorage_Text;
		goto IL_02a5;
		IL_0223:
		text2 = Strings.PositionTextVariableNotifiableRValue_Text;
		goto IL_02a5;
		IL_0217:
		text2 = Strings.PositionTextVariableNotifiableLValue_Text;
		goto IL_02a5;
		IL_022c:
		text2 = Strings.PositionTextCallNotifiableFBInstance_Text;
		goto IL_02a5;
		IL_01ff:
		text2 = Strings.PositionTextExecuteNotifiableExecutable_Text;
		goto IL_02a5;
		IL_0250:
		text2 = Strings.PositionTextLowerBoundExpression_Text;
		goto IL_02a5;
		IL_026b:
		text2 = Strings.PositionTextHysteresis_Text;
		goto IL_02a5;
		IL_0259:
		text2 = Strings.PositionTextUpperBoundExpression_Text;
		goto IL_02a5;
		IL_023e:
		text2 = Strings.PositionTextExpression_Text;
		goto IL_02a5;
		IL_0262:
		text2 = Strings.PositionTextComparison_Text;
		goto IL_02a5;
		IL_0247:
		text2 = Strings.PositionTextExpressionToCompareWith_Text;
		goto IL_02a5;
		IL_01c3:
		text2 = Strings.PositionTextAlarmClassPriority_Text;
		goto IL_02a5;
		IL_01cf:
		text2 = Strings.PositionTextAlarmClassArchiving_Text;
		goto IL_02a5;
		IL_01db:
		text2 = Strings.PositionTextAlarmClassAcknowledgeMethod_Text;
		goto IL_02a5;
		IL_01e7:
		text2 = Strings.PositionTextAlarmClassAcknowledgeSeparately_Text;
		goto IL_02a5;
		IL_01f3:
		text2 = Strings.PositionTextMessageNotifiableMessage_Text;
		goto IL_02a5;
	}

	protected virtual string GetContentString(EditorPosition position)
	{
		return string.Empty;
	}

	protected virtual string GetContentString(EmbeddedSubelement subElement, int iRowIdentifier, byte byCol, EditorPosition position)
	{
		return string.Empty;
	}

	public string GetContentString(ref long nPosition, ref int nLength, bool bWord)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		EditorPosition position = (EditorPosition)(nPosition & 0xFF);
		EmbeddedSubelement subElement = (EmbeddedSubelement)0;
		int iRowIdentifier = 0;
		byte byCol = 0;
		if (EditorPositionCalculator.DetermineEditorPosition((EditorPosition)nPosition, ref subElement, ref iRowIdentifier, ref byCol))
		{
			return GetContentString(subElement, iRowIdentifier, byCol, position);
		}
		return GetContentString(position);
	}

	public IMessage Replace2(long nPosition, int nLength, string stReplacement)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		long nPositionId = 0L;
		short nPositionOffset = 0;
		PositionHelper.SplitPosition(nPosition, out nPositionId, out nPositionOffset);
		EditorPosition position = (EditorPosition)(nPositionId & 0xFF);
		EmbeddedSubelement subElement = (EmbeddedSubelement)0;
		int iRowIdentifier = 0;
		byte byCol = 0;
		if (EditorPositionCalculator.DetermineEditorPosition((EditorPosition)nPositionId, ref subElement, ref iRowIdentifier, ref byCol))
		{
			return Replace(nPosition, subElement, iRowIdentifier, byCol, position, nPositionOffset, nLength, stReplacement);
		}
		return Replace(nPosition, position, nPositionOffset, nLength, stReplacement);
	}

	protected virtual IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		return null;
	}

	protected virtual IMessage Replace(long nPosition, EmbeddedSubelement subElement, int iRowIdentifier, byte byCol, EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		return null;
	}

	public virtual bool AcceptsParentObject(IObject parentObject)
	{
		return AlarmCommon.AcceptsParentObject(parentObject);
	}

	public virtual bool AcceptsChildObject(Type childObjectType)
	{
		return true;
	}

	public int CheckRelationships(IObject parentObject, IObject[] childObjects)
	{
		return 0;
	}

	protected virtual string RowIdentifierToString(int iRowIdentifier, EmbeddedSubelement subElement)
	{
		return string.Format(Strings.PositionTextRow_Text, 1 + iRowIdentifier);
	}

	internal static void AddSearchableTextBlock(List<SearchableTextBlock> searchableTextBlocks, string stText, EditorPosition position, EditorPosition tablePosition)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		AddSearchableTextBlock(searchableTextBlocks, stText, (EditorPosition)(position | tablePosition));
	}

	internal static void AddSearchableTextBlock(List<SearchableTextBlock> searchableTextBlocks, string stText, EditorPosition position)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Expected I8, but got Unknown
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		SearchableTextBlock item = default(SearchableTextBlock);
		item.Text = stText;
		item.PositionIds = new long[1] { (long)position };
		item.PositionOffsets = new int[1];
		searchableTextBlocks.Add(item);
	}

	internal static bool IsValidObjectName(string stName)
	{
		return new Regex("^[a-zA-Z0-9_]*$").IsMatch(stName);
	}
}
