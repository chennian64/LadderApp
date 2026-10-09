using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class SFCGfxAdapter
{
	private GfxEdControl _control;

	private ISFCImplementationObject _implObj;

	private ISFCImplementationObject _neutralImplObj;

	private LDictionary<long, LList<GfxCell>> _cells = new LDictionary<long, LList<GfxCell>>();

	private int _nGridSize;

	private int _nPixelSize;

	private int _nStepHeight;

	private int _nStepWidth;

	private int _nActioWidth;

	private int _nQualifierWidth;

	private int _nPropertyWidth;

	private int _nUpdate;

	private int _nProjectHandle = -1;

	private Guid _objectGuid;

	private bool _bPrintMode;

	private GfxCellAttributes _operandTextAttrs = new GfxCellAttributes();

	private GfxCellAttributes _propertyTextAttrs = new GfxCellAttributes();

	private GfxCellAttributes _connectionAttrs = new GfxCellAttributes();

	private GfxCellAttributes _stepTextAttrs = new GfxCellAttributes();

	private GfxCellAttributes _stepBoxAttrs = new GfxCellAttributes();

	private GfxCellAttributes _booleanLiteralAttrs = new GfxCellAttributes();

	private GfxCellAttributes _errorTextAttrs = new GfxCellAttributes();

	private static Color s_selectionFaceColor;

	private static Color s_textColor;

	private static Color s_faceColor;

	private static Color s_backColor;

	private static Color s_onlineActiveColor;

	private static Color s_onlineInvalidColor;

	private static Color s_errorTextColor;

	private static IConverterToIEC s_converterToIEC;

	private object _draggedObject;

	private Point _dragPoint;

	private SFCCell _cellHoveredSpecial;

	public ISFCImplementationObject Implementation => _implObj;

	public bool PrintMode => _bPrintMode;

	public int ProjectHandle => _nProjectHandle;

	public Guid ObjectGuid => _objectGuid;

	public static Color SelectionFaceColor => s_selectionFaceColor;

	public static Color SelectionLineColor => ControlPaint.Dark(s_selectionFaceColor);

	public static Color OnlineActiveColor => s_onlineActiveColor;

	public static Color OnlineInvalidColor => s_onlineInvalidColor;

	public static Color TextColor => s_textColor;

	public static Color ErrorTextColor => s_errorTextColor;

	public static Color LineColor => ControlPaint.Dark(FaceColor);

	public static Color FaceColor => s_faceColor;

	public static Color BackColor => s_backColor;

	public static IConverterToIEC ConverterToIec => s_converterToIEC;

	public GfxCellAttributes PropertyTextAttrs => _propertyTextAttrs;

	public GfxCellAttributes OperandTextAttrs => _operandTextAttrs;

	public GfxCellAttributes BooleanLiteral => _booleanLiteralAttrs;

	public GfxCellAttributes StepTextAttrs => _stepTextAttrs;

	public GfxCellAttributes StepBoxAttrs => _stepBoxAttrs;

	public GfxCellAttributes ConnectionAttrs => _connectionAttrs;

	public GfxCellAttributes ErrorTextAttrs => _errorTextAttrs;

	public int GridSize => _nGridSize;

	public int PixelSize => _nPixelSize;

	public int StepHeight => _nStepHeight;

	public int StepWidth => _nStepWidth;

	public int QualifierWidth => _nQualifierWidth;

	public int ActionWidth => _nActioWidth;

	public int PropertyWidth => _nPropertyWidth;

	public GfxEdControl Control => _control;

	public bool DebugMode => false;

	public OnlineVarRefEventHandler OnlineVarRefChanged => new OnlineVarRefEventHandler(OnOnlineVarRefChanged);

	public object DraggedObject => _draggedObject;

	public Point DropPoint => _dragPoint;

	public SFCCell HoveredSpecialCell
	{
		get
		{
			return _cellHoveredSpecial;
		}
		set
		{
			_cellHoveredSpecial = value;
		}
	}

	public ISFCDropCell HangingDropStartCell { get; set; }

	public Pos HangingDropStartPos { get; set; }

	public IToolBoxItem HangingDropItem { get; set; }

	public SFCGfxAdapter(GfxEdControl control, bool bPrintMode)
	{
		_bPrintMode = bPrintMode;
		_control = control;
		_control.KeyDown += OnControlKeyDown;
		_control.NeighborCellHandler = MyNeighborCellHandler;
		UpdateProperties();
	}

	public void SetObject(int nProjectHandle, Guid objectGuid, ISFCImplementationObject implObj)
	{
		_implObj = implObj;
		_nProjectHandle = nProjectHandle;
		_objectGuid = objectGuid;
	}

	public void SetNeutralImplementationObject(ISFCImplementationObject neutralImpl)
	{
		_neutralImplObj = neutralImpl;
	}

	public string GetNeutralString(ISFCItem item, string stDefaultText)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		string result = stDefaultText;
		if (_neutralImplObj != null && item != null)
		{
			ISFCItem val = _neutralImplObj.FindItem(item.Id);
			if (val is ISFCTransition)
			{
				result = ((ISFCElement)(ISFCTransition)val).VariableName;
			}
			else if (val is ISFCStep)
			{
				result = ((ISFCElement)(ISFCStep)val).VariableName;
			}
			else if (val is ISFCActionAssociation)
			{
				result = ((ISFCElement)(ISFCActionAssociation)val).VariableName;
			}
		}
		return result;
	}

	public void BeginUpdate()
	{
		if (_nUpdate <= 0)
		{
			Control.BeginUpdate();
			_nUpdate = 0;
		}
		_nUpdate++;
	}

	public void EndUpdate()
	{
		_nUpdate--;
		if (_nUpdate == 0)
		{
			Control.EndUpdate();
		}
	}

	public void Save(bool bCommit)
	{
		EndEdit(bCommit);
	}

	public void EndEdit(bool bCommit)
	{
		foreach (GfxCell selectedCell in _control.SelectedCells)
		{
			if (selectedCell is SFCTextCell)
			{
				((SFCTextCell)selectedCell).EndEdit(!bCommit);
			}
		}
	}

	public void UpdateProperties()
	{
		s_selectionFaceColor = Color.FromArgb(247, 226, 234);
		s_textColor = Color.Black;
		s_faceColor = Color.FromArgb(226, 234, 247);
		s_backColor = Color.Transparent;
		s_onlineActiveColor = Color.Blue;
		s_onlineInvalidColor = Color.DarkGray;
		s_errorTextColor = Color.Red;
		Font font = new Font(TextOptionsHelper.Font, TextOptionsHelper.FontSize);
		_operandTextAttrs.Define(StandardCellAttributes.FORE_COLOR, TextColor);
		_operandTextAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_operandTextAttrs.Define(StandardCellAttributes.FONT, font);
		_propertyTextAttrs.Define(StandardCellAttributes.FORE_COLOR, ControlPaint.LightLight(TextColor));
		_propertyTextAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_propertyTextAttrs.Define(StandardCellAttributes.FONT, font);
		_connectionAttrs.Define(StandardCellAttributes.FORE_COLOR, FaceColor);
		_connectionAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_connectionAttrs.Define(StandardCellAttributes.FONT, font);
		_stepBoxAttrs.Define(StandardCellAttributes.FORE_COLOR, FaceColor);
		_stepBoxAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_stepBoxAttrs.Define(StandardCellAttributes.FONT, font);
		_booleanLiteralAttrs.Define(StandardCellAttributes.FORE_COLOR, TextOptionsHelper.BooleanForegroundColor);
		_booleanLiteralAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_booleanLiteralAttrs.Define(StandardCellAttributes.FONT, font);
		Font value = new Font(font.FontFamily, font.Size, font.Style | FontStyle.Bold);
		_stepTextAttrs.Define(StandardCellAttributes.FORE_COLOR, TextColor);
		_stepTextAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_stepTextAttrs.Define(StandardCellAttributes.FONT, value);
		Font value2 = new Font(font.FontFamily, font.Size, font.Style | FontStyle.Bold | FontStyle.Strikeout);
		_errorTextAttrs.Define(StandardCellAttributes.FORE_COLOR, ErrorTextColor);
		_errorTextAttrs.Define(StandardCellAttributes.BACK_COLOR, BackColor);
		_errorTextAttrs.Define(StandardCellAttributes.FONT, value2);
		_nStepHeight = OptionsHelper.StepHeight;
		_nStepWidth = OptionsHelper.StepWidth;
		_nQualifierWidth = OptionsHelper.QualifierWidth;
		_nActioWidth = OptionsHelper.ActionWidth;
		_nPropertyWidth = OptionsHelper.PropertyWidth;
		if (Control != null)
		{
			using Graphics graphics = Control.CreateGraphics();
			if (PrintMode)
			{
				graphics.PageUnit = GraphicsUnit.Millimeter;
				graphics.PageScale = 0.1f;
			}
			_nGridSize = graphics.MeasureString("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_", font).ToSize().Height + 2;
			_nPixelSize = Math.Max(_nGridSize / 9, 1);
		}
		s_converterToIEC = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetConverterToIEC(true, true, (DisplayMode)WatchOptionsHelper.DisplayMode);
	}

	public void ClearCells()
	{
		Control.Cells.Clear();
		_cells.Clear();
	}

	private void RegisterCell(GfxCell cell)
	{
		if (!_cells.TryGetValue((long)cell.Tag, out var value))
		{
			value = new LList<GfxCell>();
			_cells[(long)cell.Tag] = value;
		}
		value.Add(cell);
	}

	public void AddCell(GfxCell cell)
	{
		RegisterCell(cell);
		Control.Cells.Add(cell);
	}

	public void AddCell(GfxCell parent, GfxCell cell)
	{
		RegisterCell(cell);
		parent.Cells.Add(cell);
	}

	public void RemoveCell(GfxCell cell)
	{
		for (int num = cell.Cells.Count - 1; num >= 0; num--)
		{
			RemoveCell(cell, cell.Cells[num]);
		}
		if (_cells.ContainsKey((long)cell.Tag))
		{
			_cells.Remove((long)cell.Tag);
		}
		Control.Cells.Remove(cell);
	}

	public void RemoveCell(GfxCell parent, GfxCell cell)
	{
		for (int num = cell.Cells.Count - 1; num >= 0; num--)
		{
			RemoveCell(cell, cell.Cells[num]);
		}
		if (_cells.ContainsKey((long)cell.Tag))
		{
			_cells.Remove((long)cell.Tag);
		}
		parent.Cells.Remove(cell);
	}

	public GfxCell GetCell(long lId, int nIndex = 0)
	{
		if (_cells.TryGetValue(lId, out var value))
		{
			int index = Math.Min(nIndex, value.Count - 1);
			return value[index];
		}
		return null;
	}

	private void OnOnlineVarRefChanged(IOnlineVarRef varRef)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (varRef is IOnlineVarRef2 && ((IOnlineVarRef2)varRef).Tag is SFCCell sFCCell)
		{
			sFCCell.Refresh();
		}
	}

	private void OnControlKeyDown(object sender, KeyEventArgs e)
	{
		switch (e.KeyCode)
		{
		case Keys.Return:
		case Keys.Space:
			if (_control.FocusedCell is SFCTextCell sFCTextCell)
			{
				sFCTextCell.BeginEdit();
			}
			break;
		case Keys.Left:
		case Keys.Up:
		case Keys.Right:
		case Keys.Down:
		{
			bool bAlternative = (e.Modifiers & Keys.Alt) == Keys.Alt;
			GfxCell cell = ((_control.SelectedCells.Count > 0) ? _control.SelectedCells[0] : null);
			GfxCell gfxCell = null;
			switch (e.KeyCode)
			{
			case Keys.Left:
				gfxCell = _control.GetSelectableLeftNeighborCell(cell, bAlternative);
				break;
			case Keys.Up:
				gfxCell = _control.GetSelectableTopNeighborCell(cell, bAlternative);
				break;
			case Keys.Right:
				gfxCell = _control.GetSelectableRightNeighborCell(cell, bAlternative);
				break;
			case Keys.Down:
				gfxCell = _control.GetSelectableBottomNeighborCell(cell, bAlternative);
				break;
			}
			if (gfxCell != null)
			{
				_control.DeselectAll();
				gfxCell.Selected = true;
				_control.FocusedCell = gfxCell;
				_control.EnsureVisible(gfxCell);
			}
			break;
		}
		}
	}

	private GfxCell MyNeighborCellHandler(GfxCell cell, GfxDirection direction, bool bAlternative)
	{
		if (cell != null && cell is SFCCell)
		{
			return ((SFCCell)cell).GetNeighborCell(direction, bAlternative);
		}
		return null;
	}

	public IToolBoxItem ToolBoxItemFromDataObject(IDataObject dataObject, IToolBoxItem[] toolBoxItems)
	{
		if (dataObject != null)
		{
			foreach (IToolBoxItem val in toolBoxItems)
			{
				if (dataObject.GetDataPresent(((object)val).GetType()))
				{
					return val;
				}
			}
		}
		return null;
	}

	public void SetDropContext(DragEventArgs e, IToolBoxItem[] toolBoxItems)
	{
		_cellHoveredSpecial = null;
		if (e != null)
		{
			_ = e.Data;
			Point p = (_dragPoint = Control.PointToCanvas(Control.PointToClient(new Point(e.X, e.Y))));
			IToolBoxItem val = ToolBoxItemFromDataObject(e.Data, toolBoxItems);
			if (_draggedObject != val)
			{
				_draggedObject = val;
			}
			SetDropContextForEmbeddedCells(_control.Cells, e, val, p);
		}
		else
		{
			_draggedObject = null;
			_cellHoveredSpecial = null;
		}
	}

	private void SetDropContextForCell(ISFCDropCell dropCell, DragEventArgs e, object draggedObject, Point p)
	{
		if (dropCell.GetDropPosition(draggedObject, p) != 0 && draggedObject is IToolBoxItem)
		{
			e.Effect = DragDropEffects.Copy;
		}
	}

	private void SetDropContextForEmbeddedCells(GfxCellCollection cells, DragEventArgs e, object draggedObject, Point p)
	{
		foreach (GfxCell cell in cells)
		{
			if (cell is ISFCDropCell dropCell)
			{
				SetDropContextForCell(dropCell, e, draggedObject, p);
			}
			if (cell.Cells.Count > 0)
			{
				SetDropContextForEmbeddedCells(cell.Cells, e, draggedObject, p);
			}
		}
	}
}
