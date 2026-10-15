#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.POUImage;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class ElementPaintVisitor : AbstractCFCItemVisitor
{
	private enum KindOfTextCell
	{
		Standard,
		BoxType,
		Comment,
		ConnectionMark,
		PageName,
		PageDescription
	}

	private GfxEdAdapter _adapter;

	private LHashSet<long> _filter;

	private LStack<GfxCell> _cellStack = new LStack<GfxCell>();

	private KindOfTextCell _currentKindOfTextCell;

	private static GfxCellAttributes s_standardAttributes;

	private static GfxCellAttributes s_boxTypeAttributes;

	private static GfxCellAttributes s_commentAttributes;

	private static GfxCellAttributes s_pageNameAttributes;

	private static GfxCellAttributes s_pageDescriptionAttributes;

	static ElementPaintVisitor()
	{
		UpdateAttributes();
	}

	private static void UpdateAttributes()
	{
		s_standardAttributes = new GfxCellAttributes(GfxCell.DefaultAttributes);
		s_standardAttributes.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		s_standardAttributes.Define(StandardCellAttributes.BACK_COLOR, Color.FromArgb(226, 234, 247));
		s_standardAttributes.Define(StandardCellAttributes.FONT, Attrs.Font);
		Font prototype = s_standardAttributes[StandardCellAttributes.FONT] as Font;
		Font value = new Font(prototype, FontStyle.Bold);
		s_boxTypeAttributes = new GfxCellAttributes(s_standardAttributes);
		s_boxTypeAttributes.Define(StandardCellAttributes.FONT, value);
		Font value2 = new Font(prototype, FontStyle.Italic);
		s_commentAttributes = new GfxCellAttributes(GfxCell.DefaultAttributes);
		s_commentAttributes.Define(StandardCellAttributes.FORE_COLOR, Color.Teal);
		s_commentAttributes.Define(StandardCellAttributes.BACK_COLOR, Color.FromArgb(226, 234, 247));
		s_commentAttributes.Define(StandardCellAttributes.FONT, value2);
		s_pageNameAttributes = new GfxCellAttributes(s_standardAttributes);
		s_pageNameAttributes.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		s_pageNameAttributes.Define(StandardCellAttributes.BACK_COLOR, Color.FromArgb(255, 206, 113));
		s_pageDescriptionAttributes = new GfxCellAttributes(s_standardAttributes);
		s_pageDescriptionAttributes.Define(StandardCellAttributes.FORE_COLOR, Color.Black);
		s_pageDescriptionAttributes.Define(StandardCellAttributes.BACK_COLOR, Color.FromArgb(255, 206, 113));
		s_pageDescriptionAttributes.Define(StandardCellAttributes.FONT, value2);
	}

	public ElementPaintVisitor(GfxEdAdapter adapter)
	{
		UpdateAttributes();
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
	}

	public ElementPaintVisitor(GfxEdAdapter adapter, LHashSet<long> filter)
		: this(adapter)
	{
		_filter = filter;
	}

	protected override void DoAction(ICFCPin item)
	{
		AddCellForPin(item);
	}

	protected override void DoAction(ICFCText item)
	{
		AddCellForText(item);
	}

	protected override bool DoAction(ICFCElement item)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0080: Unknown result type (might be due to invalid IL or missing references)
		//IL_0337: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ca: Unknown result type (might be due to invalid IL or missing references)
		if (item == null)
		{
			throw new ArgumentNullException("item");
		}
		GfxCell gfxCell = AddCellForElement(item);
		try
		{
			_cellStack.Push(gfxCell);
			if (item.Inputs != null)
			{
				foreach (ICFCItem item2 in (IEnumerable)item.Inputs)
				{
					item2.Accept((ICFCItemVisitor)(object)this);
				}
			}
			if (item.Outputs != null)
			{
				foreach (ICFCItem item3 in (IEnumerable)item.Outputs)
				{
					item3.Accept((ICFCItemVisitor)(object)this);
				}
			}
			Guid guid = TypeGuidAttribute.FromObject((object)item).Guid;
			if (guid == APEnvironment.CFCBoxElementTypeGuid)
			{
				if (item.Texts != null)
				{
					for (int i = 0; i < item.Inputs.Count + item.Outputs.Count; i++)
					{
						item.Texts[i].Accept((ICFCItemVisitor)(object)this);
					}
					try
					{
						_currentKindOfTextCell = KindOfTextCell.BoxType;
						item.Texts[item.Inputs.Count + item.Outputs.Count].Accept((ICFCItemVisitor)(object)this);
					}
					finally
					{
						_currentKindOfTextCell = KindOfTextCell.Standard;
					}
					for (int j = item.Inputs.Count + item.Outputs.Count + 1; j < item.Texts.Count; j++)
					{
						item.Texts[j].Accept((ICFCItemVisitor)(object)this);
					}
				}
			}
			else if (guid == APEnvironment.CFCComposerElementTypeGuid)
			{
				if (item.Texts != null)
				{
					for (int k = 0; k < item.Inputs.Count; k++)
					{
						item.Texts[k].Accept((ICFCItemVisitor)(object)this);
					}
					try
					{
						_currentKindOfTextCell = KindOfTextCell.BoxType;
						item.Texts[item.Inputs.Count].Accept((ICFCItemVisitor)(object)this);
					}
					finally
					{
						_currentKindOfTextCell = KindOfTextCell.Standard;
					}
				}
			}
			else if (guid == APEnvironment.CFCSelectorElementTypeGuid)
			{
				if (item.Texts != null)
				{
					try
					{
						_currentKindOfTextCell = KindOfTextCell.BoxType;
						item.Texts[0].Accept((ICFCItemVisitor)(object)this);
					}
					finally
					{
						_currentKindOfTextCell = KindOfTextCell.Standard;
					}
					for (int l = 1; l <= item.Outputs.Count; l++)
					{
						item.Texts[l].Accept((ICFCItemVisitor)(object)this);
					}
				}
			}
			else
			{
				try
				{
					if (guid == APEnvironment.CFCCommentElementTypeGuid)
					{
						_currentKindOfTextCell = KindOfTextCell.Comment;
					}
					else if (guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
					{
						_currentKindOfTextCell = KindOfTextCell.ConnectionMark;
					}
					else if (guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
					{
						_currentKindOfTextCell = KindOfTextCell.ConnectionMark;
					}
					if (item.Texts != null)
					{
						foreach (ICFCItem item4 in (IEnumerable)item.Texts)
						{
							item4.Accept((ICFCItemVisitor)(object)this);
						}
					}
				}
				finally
				{
					_currentKindOfTextCell = KindOfTextCell.Standard;
				}
			}
			if (gfxCell is CFCBoxElementCell && _adapter.ShowBoxIcon)
			{
				string text = ((ICFCText)item.Texts[item.Inputs.Count + item.Outputs.Count]).Text;
				if (!text.Equals("???"))
				{
					IEnumerable<ISignature2> enumerable = Common.FindSignaturesByName(_adapter.Host.ProjectHandle, _adapter.Host.ObjectGuid, text, bForceLoadLibraries: false);
					if (enumerable != null)
					{
						Image image = null;
						image = ((enumerable.Count() != 0) ? GetBoxImage((ISignature)(object)enumerable.First(), text) : GetBoxImage(null, text));
						((CFCBoxElementCell)gfxCell).Image = image;
					}
				}
			}
		}
		finally
		{
			_cellStack.Pop();
		}
		return false;
	}

	protected override bool DoAction(ICFCImplementationObject impl)
	{
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Expected O, but got Unknown
		if (impl == null)
		{
			throw new ArgumentNullException("impl");
		}
		if (impl.Items != null)
		{
			foreach (ICFCItem item in (IEnumerable)impl.Items)
			{
				ICFCItem val = item;
				if (_filter == null || _filter.Contains(val.Id))
				{
					val.Accept((ICFCItemVisitor)(object)this);
				}
			}
		}
		return false;
	}

	protected override bool DoAction(ICFCPage item)
	{
		try
		{
			_currentKindOfTextCell = KindOfTextCell.PageName;
			((ICFCItem)item.Name).Accept((ICFCItemVisitor)(object)this);
		}
		finally
		{
			_currentKindOfTextCell = KindOfTextCell.Standard;
		}
		try
		{
			_currentKindOfTextCell = KindOfTextCell.PageDescription;
			((ICFCItem)item.Description).Accept((ICFCItemVisitor)(object)this);
		}
		finally
		{
			_currentKindOfTextCell = KindOfTextCell.Standard;
		}
		return false;
	}

	private CFCCell AddCellForPin(ICFCPin pin)
	{
		Debug.Assert(pin != null);
		CFCCell cFCCell = new CFCPinCell(_adapter, ((ICFCItem)pin).Id);
		AddCell(cFCCell);
		return cFCCell;
	}

	private GfxCell AddCellForText(ICFCText text)
	{
		Debug.Assert(text != null);
		CFCCell cFCCell;
		switch (_currentKindOfTextCell)
		{
		case KindOfTextCell.Comment:
			cFCCell = new CFCPlainTextCell(_adapter, ((ICFCItem)text).Id, multiline: true, hasFrame: true, StringAlignment.Near, null);
			break;
		case KindOfTextCell.Standard:
		case KindOfTextCell.BoxType:
			cFCCell = new CFCSynEdTextCell(_adapter, ((ICFCItem)text).Id);
			break;
		case KindOfTextCell.PageDescription:
			cFCCell = new CFCPlainTextCell(_adapter, ((ICFCItem)text).Id, multiline: false, hasFrame: false, StringAlignment.Near, Strings.EnterThePageDescriptionHere);
			SetModificationToAttribute(text, s_pageDescriptionAttributes);
			break;
		case KindOfTextCell.PageName:
			cFCCell = new CFCPlainTextCell(_adapter, ((ICFCItem)text).Id, multiline: false, hasFrame: false, StringAlignment.Near, Strings.EnterThePageNameHere);
			SetModificationToAttribute(text, s_pageNameAttributes);
			break;
		case KindOfTextCell.ConnectionMark:
			cFCCell = new CFCSynEdTextCell(_adapter, ((ICFCItem)text).Id);
			break;
		default:
			Debug.Fail("Unknown current kind of text cell.");
			cFCCell = new CFCPlainTextCell(_adapter, ((ICFCItem)text).Id, multiline: false, hasFrame: true, StringAlignment.Near, null);
			break;
		}
		AddCell(cFCCell);
		return cFCCell;
	}

	private static void SetModificationToAttribute(ICFCText text, GfxCellAttributes attrs)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		//IL_0085: Unknown result type (might be due to invalid IL or missing references)
		if (text is ICFCModification && ((ICFCModification)text).IsModified)
		{
			if (((ICFCModification)text).Added)
			{
				attrs.Define(StandardCellAttributes.BACK_COLOR, Color.Green);
			}
			else if (((ICFCModification)text).Changed)
			{
				attrs.Define(StandardCellAttributes.BACK_COLOR, Color.Red);
			}
			else if (((ICFCModification)text).Deleted)
			{
				attrs.Define(StandardCellAttributes.BACK_COLOR, Color.Blue);
			}
			else if (((ICFCModification)text).Accepted)
			{
				attrs.Define(StandardCellAttributes.BACK_COLOR, Color.Gold);
			}
		}
	}

	private GfxCell AddCellForElement(ICFCElement element)
	{
		Debug.Assert(element != null);
		Guid guid = TypeGuidAttribute.FromObject((object)element).Guid;
		CFCCell cFCCell = null;
		if (guid == APEnvironment.CFCInputElementTypeGuid)
		{
			cFCCell = new CFCInputElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCOutputElementTypeGuid)
		{
			cFCCell = new CFCOutputElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCBoxElementTypeGuid)
		{
			cFCCell = new CFCBoxElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCJumpElementTypeGuid)
		{
			cFCCell = new CFCJumpElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCLabelElementTypeGuid)
		{
			cFCCell = new CFCLabelElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCReturnElementTypeGuid)
		{
			cFCCell = new CFCReturnElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCComposerElementTypeGuid)
		{
			cFCCell = new CFCComposerElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCSelectorElementTypeGuid)
		{
			cFCCell = new CFCSelectorElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCCommentElementTypeGuid)
		{
			cFCCell = new CFCCommentElementCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
		{
			cFCCell = new CFCSourceConnectionMarkCell(_adapter, ((ICFCItem)element).Id);
		}
		else if (guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
		{
			cFCCell = new CFCSinkConnectionMarkCell(_adapter, ((ICFCItem)element).Id);
		}
		if (cFCCell != null)
		{
			try
			{
				if (guid == APEnvironment.CFCCommentElementTypeGuid)
				{
					_currentKindOfTextCell = KindOfTextCell.Comment;
				}
				else if (guid == APEnvironment.CFCSinkConnectionMarkTypeGuid)
				{
					_currentKindOfTextCell = KindOfTextCell.ConnectionMark;
				}
				else if (guid == APEnvironment.CFCSourceConnectionMarkTypeGuid)
				{
					_currentKindOfTextCell = KindOfTextCell.ConnectionMark;
				}
				ICFCModification val = (ICFCModification)(object)((element is ICFCModification) ? element : null);
				if (val != null && cFCCell is CFCBasicElementCell)
				{
					if (val.Accepted)
					{
						((CFCBasicElementCell)cFCCell).Accepted = true;
					}
					else if (val.Added)
					{
						((CFCBasicElementCell)cFCCell).Added = true;
					}
					else if (val.Changed)
					{
						((CFCBasicElementCell)cFCCell).Changed = true;
					}
					else if (val.Deleted)
					{
						((CFCBasicElementCell)cFCCell).Deleted = true;
					}
				}
				AddCell(cFCCell);
			}
			finally
			{
				_currentKindOfTextCell = KindOfTextCell.Standard;
			}
		}
		return cFCCell;
	}

	private void AddCell(CFCCell cell)
	{
		Debug.Assert(cell != null);
		ICFCItem val = _adapter.Host.ImplementationObject.Find(cell.ItemId);
		Debug.Assert(val != null);
		switch (_currentKindOfTextCell)
		{
		case KindOfTextCell.BoxType:
			cell.Attributes = s_boxTypeAttributes;
			break;
		case KindOfTextCell.Comment:
			cell.Attributes = s_commentAttributes;
			break;
		case KindOfTextCell.PageDescription:
			cell.Attributes = s_pageDescriptionAttributes;
			break;
		case KindOfTextCell.PageName:
			cell.Attributes = s_pageNameAttributes;
			break;
		case KindOfTextCell.Standard:
		case KindOfTextCell.ConnectionMark:
			cell.Attributes = s_standardAttributes;
			break;
		default:
			Debug.Fail("Unknown current kind of text cell.");
			cell.Attributes = s_standardAttributes;
			break;
		}
		cell.Bounds = _adapter.GridToPixel(val.Bounds);
		cell.LocalEnabled = false;
		_adapter.AddCell(cell);
		if (_cellStack.Count > 0)
		{
			GfxCell gfxCell = _cellStack.Peek();
			Debug.Assert(gfxCell != null);
			gfxCell.Cells.Add(cell);
		}
		else
		{
			_adapter.Control.Cells.Add(cell);
		}
	}

	private Image GetBoxImage(ISignature signature, string stBoxType)
	{
		int num = -1;
		Guid guid = Guid.Empty;
		if (signature != null)
		{
			IProject[] projects = ((IEngine)APEnvironment.Engine).Projects.Projects;
			foreach (IProject val in projects)
			{
				if (string.IsNullOrEmpty(signature.LibraryPath) && val.Primary)
				{
					num = val.Handle;
					break;
				}
				if (string.Equals(val.Id, signature.LibraryPath, StringComparison.OrdinalIgnoreCase))
				{
					num = val.Handle;
					break;
				}
			}
			guid = signature.ObjectGuid;
		}
		if (num >= 0 && guid != Guid.Empty && ((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(num, guid))
		{
			IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(num, guid);
			Debug.Assert(objectToRead != null);
			IObjectProperty property = objectToRead.GetProperty(Common.GUID_POUIMAGEPROPERTY);
			IPOUImageProperty2 val2 = (IPOUImageProperty2)(object)((property is IPOUImageProperty2) ? property : null);
			if (val2 != null && ((IPOUImageProperty)val2).RenderedImage != null)
			{
				return ((IPOUImageProperty)val2).RenderedImage;
			}
			return null;
		}
		Icon icon = null;
		switch (stBoxType.Trim())
		{
		case "EQ":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorEqBig.ico");
			break;
		case "NE":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorNeBig.ico");
			break;
		case "LT":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorLtBig.ico");
			break;
		case "GT":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorGtBig.ico");
			break;
		case "LE":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorLeBig.ico");
			break;
		case "GE":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorGeBig.ico");
			break;
		case "AND":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorAndBig.ico");
			break;
		case "OR":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorOrBig.ico");
			break;
		case "XOR":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorXorBig.ico");
			break;
		case "ADD":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorAddBig.ico");
			break;
		case "SUB":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorSubBig.ico");
			break;
		case "MUL":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorMulBig.ico");
			break;
		case "DIV":
			icon = ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.OperatorDivBig.ico");
			break;
		}
		if (icon != null)
		{
			Bitmap bitmap = icon.ToBitmap();
			bitmap.MakeTransparent(Color.White);
			return new Bitmap(bitmap);
		}
		return null;
	}
}
