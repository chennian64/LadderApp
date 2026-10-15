using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class MoveConnectionLineAction : AbstractRoutingAction
{
	private enum MovingLineAction
	{
		PositiveOffsetHorizontal,
		NegativeOffsetVertical,
		PositiveOffsetVertical,
		NegativeOffsetHorizontal
	}

	private enum IntermediateJointMode : byte
	{
		None,
		Joint,
		JointCandidate
	}

	private ICFCLineSegment _lineSegment;

	private Point _pointGrid;

	private RoutingTable _routingTable;

	private MovingLineAction _action;

	private GfxEdAdapter _adapter;

	private ICFCPoint _newStartpoint;

	private ICFCPoint _newEndpoint;

	private int _nOffset;

	public override string Description => string.Empty;

	public ICFCPoint NewStartpoint => _newStartpoint;

	public ICFCPoint NewEndpoint => _newEndpoint;

	public MoveConnectionLineAction(IHost host, ICFCLineSegment lineSegment, ICFCRoutingImplementationObject implementationObject, Point pointGrid, RoutingTable routingTable, GfxEdAdapter adapter)
		: base(host, implementationObject)
	{
		_lineSegment = lineSegment;
		_pointGrid = pointGrid;
		_routingTable = routingTable;
		_adapter = adapter;
		_newStartpoint = APEnvironment.CreateCFCPoint();
		_newEndpoint = APEnvironment.CreateCFCPoint();
		_nOffset = CreateNewPoints();
	}

	private bool CheckExistingConnections(ICFCPoint newStartpoint, ICFCPoint newEndpoint)
	{
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_008b: Unknown result type (might be due to invalid IL or missing references)
		//IL_008d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0094: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Invalid comparison between Unknown and I4
		//IL_0196: Unknown result type (might be due to invalid IL or missing references)
		//IL_010a: Unknown result type (might be due to invalid IL or missing references)
		bool num = _lineSegment.StartPoint.IsJoint || _lineSegment.EndPoint.IsJoint;
		bool flag = _routingTable.GetConnectionIds(newStartpoint.X, newStartpoint.Y).Any((long p) => _lineSegment.ExistingConnections.Any((ICFCRoutingConnection t) => t.ConnectionId == p));
		bool flag2 = _routingTable.GetConnectionIds(newEndpoint.X, newEndpoint.Y).Any((long p) => _lineSegment.ExistingConnections.Any((ICFCRoutingConnection t) => t.ConnectionId == p));
		if (num && !(flag2 || flag))
		{
			return false;
		}
		Orientation orientation = _lineSegment.Orientation;
		if ((int)orientation != 0)
		{
			if ((int)orientation == 1)
			{
				int num2 = Math.Min(newStartpoint.Y, newEndpoint.Y);
				int num3 = Math.Max(newStartpoint.Y, newEndpoint.Y);
				for (int i = num2; i < num3; i++)
				{
					if (i != num2 && i != num3 - 1 && _routingTable.GetConnectionIds(newStartpoint.X, i).Any((long p) => _lineSegment.ExistingConnections.Any((ICFCRoutingConnection t) => t.ConnectionId != p)) && ((Enum)_routingTable.GetPointFlags(new Point(newStartpoint.X, i))).HasFlag((Enum)(object)(PointFlags)10))
					{
						return false;
					}
				}
			}
		}
		else
		{
			int num2 = Math.Min(newStartpoint.X, newEndpoint.X);
			int num3 = Math.Max(newStartpoint.X, newEndpoint.X);
			for (int j = num2; j < num3; j++)
			{
				if (_routingTable.GetConnectionIds(j, newStartpoint.Y).Any((long p) => _lineSegment.ExistingConnections.Any((ICFCRoutingConnection t) => t.ConnectionId != p)) && ((Enum)_routingTable.GetPointFlags(new Point(j, newStartpoint.Y))).HasFlag((Enum)(object)(PointFlags)5))
				{
					return false;
				}
			}
		}
		return true;
	}

	private bool IsLineMovedOverControlPoint(Point point)
	{
		int num = _routingTable.GetTopConnectionIds(point.X, point.Y).Count();
		int num2 = _routingTable.GetBottomConnectionIds(point.X, point.Y).Count();
		int num3 = _routingTable.GetLeftConnectionIds(point.X, point.Y).Count();
		int num4 = _routingTable.GetRightConnectionIds(point.X, point.Y).Count();
		if (_action == MovingLineAction.NegativeOffsetHorizontal && num > 0)
		{
			return true;
		}
		if (_action == MovingLineAction.PositiveOffsetHorizontal && num2 > 0)
		{
			return true;
		}
		if (_action == MovingLineAction.NegativeOffsetVertical && num3 > 0)
		{
			return true;
		}
		if (_action == MovingLineAction.PositiveOffsetVertical && num4 > 0)
		{
			return true;
		}
		return false;
	}

	public override object Redo()
	{
		//IL_0398: Unknown result type (might be due to invalid IL or missing references)
		//IL_039d: Unknown result type (might be due to invalid IL or missing references)
		//IL_039f: Unknown result type (might be due to invalid IL or missing references)
		//IL_03c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_03a3: Unknown result type (might be due to invalid IL or missing references)
		//IL_03a6: Invalid comparison between Unknown and I4
		//IL_03e9: Unknown result type (might be due to invalid IL or missing references)
		//IL_13b1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0589: Unknown result type (might be due to invalid IL or missing references)
		//IL_058f: Unknown result type (might be due to invalid IL or missing references)
		//IL_05a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_05a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_05be: Unknown result type (might be due to invalid IL or missing references)
		//IL_04b5: Unknown result type (might be due to invalid IL or missing references)
		//IL_04bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_04cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_04d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0462: Unknown result type (might be due to invalid IL or missing references)
		//IL_041c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0854: Unknown result type (might be due to invalid IL or missing references)
		//IL_085a: Unknown result type (might be due to invalid IL or missing references)
		//IL_086c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0872: Unknown result type (might be due to invalid IL or missing references)
		//IL_07a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_07ae: Unknown result type (might be due to invalid IL or missing references)
		//IL_07c0: Unknown result type (might be due to invalid IL or missing references)
		//IL_07c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0755: Unknown result type (might be due to invalid IL or missing references)
		//IL_070f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0610: Unknown result type (might be due to invalid IL or missing references)
		//IL_0484: Unknown result type (might be due to invalid IL or missing references)
		//IL_043e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0777: Unknown result type (might be due to invalid IL or missing references)
		//IL_0731: Unknown result type (might be due to invalid IL or missing references)
		//IL_0974: Unknown result type (might be due to invalid IL or missing references)
		//IL_097b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0551: Unknown result type (might be due to invalid IL or missing references)
		//IL_0557: Unknown result type (might be due to invalid IL or missing references)
		//IL_09f9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a09: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a0e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a10: Unknown result type (might be due to invalid IL or missing references)
		//IL_0565: Unknown result type (might be due to invalid IL or missing references)
		//IL_056b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0f40: Unknown result type (might be due to invalid IL or missing references)
		//IL_0bdb: Unknown result type (might be due to invalid IL or missing references)
		//IL_0be2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0bf4: Unknown result type (might be due to invalid IL or missing references)
		//IL_0bfb: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a17: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a1a: Invalid comparison between Unknown and I4
		//IL_09b1: Unknown result type (might be due to invalid IL or missing references)
		//IL_09bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_06c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_06cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_0fc0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0fc6: Invalid comparison between Unknown and I4
		//IL_0c6c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c72: Unknown result type (might be due to invalid IL or missing references)
		//IL_06dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_06e3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c27: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c2d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d2d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d34: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a75: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a99: Unknown result type (might be due to invalid IL or missing references)
		//IL_0aa0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0cef: Unknown result type (might be due to invalid IL or missing references)
		//IL_0cf6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b68: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b8e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b95: Unknown result type (might be due to invalid IL or missing references)
		//IL_111b: Unknown result type (might be due to invalid IL or missing references)
		//IL_1125: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d9a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0eb6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0ebd: Unknown result type (might be due to invalid IL or missing references)
		bool flag = false;
		bool flag2 = false;
		bool flag3 = false;
		bool flag4 = false;
		ICFCPoint val = null;
		ICFCPoint val2 = null;
		LList<long> lList = new LList<long>();
		if (_impl != null)
		{
			if (_lineSegment.EndPoint.IsControlpoint && _lineSegment.StartPoint.IsControlpoint)
			{
				if (!CheckExistingConnections(_newStartpoint, _newEndpoint))
				{
					return null;
				}
				flag2 = true;
				flag = true;
			}
			else if (_lineSegment.StartPoint.IsControlpoint)
			{
				if (!CheckExistingConnections(_newStartpoint, _newEndpoint))
				{
					return null;
				}
				HandleStartpointIfControlpoint(_newStartpoint);
				if (IsLineMovedOverControlPoint(_lineSegment.StartPoint.ToPoint()))
				{
					return null;
				}
				_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint, _lineSegment.StartPoint);
				_impl.RoutingPaths.InsertPoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint, _newStartpoint);
				_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.EndPoint, _newEndpoint);
			}
			else if (_lineSegment.EndPoint.IsControlpoint)
			{
				if (!CheckExistingConnections(_newStartpoint, _newEndpoint))
				{
					return null;
				}
				HandleEndpointIfControlpoint(_newEndpoint);
				if (IsLineMovedOverControlPoint(_lineSegment.EndPoint.ToPoint()))
				{
					return null;
				}
				_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.EndPoint, _lineSegment.EndPoint);
				_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint, _newStartpoint);
				_impl.RoutingPaths.InsertPoint(_lineSegment.ExistingConnections, _newStartpoint, _newEndpoint);
			}
			else
			{
				if (!CheckExistingConnections(_newStartpoint, _newEndpoint))
				{
					return null;
				}
				flag = true;
			}
			val = _impl.RoutingPaths.GetPointBefore(_lineSegment.StartPoint);
			val2 = _impl.RoutingPaths.GetPointAfter(_lineSegment.EndPoint);
			if (val2 == null && _lineSegment.StartPoint.IsControlpoint)
			{
				val2 = _impl.RoutingPaths.GetPointAfter(_newEndpoint);
			}
			if (flag)
			{
				if (val == null || val2 == null)
				{
					return null;
				}
				if (_routingTable.IsStartOrEndpoint(_newStartpoint.ToPoint()) || _routingTable.IsStartOrEndpoint(_newEndpoint.ToPoint()))
				{
					return null;
				}
				if (val.IsControlpoint && val2.IsControlpoint && _newStartpoint.X == val.X && _newStartpoint.Y == val.Y && _newEndpoint.X == val2.X && _newEndpoint.Y == val2.Y)
				{
					_impl.RoutingPaths.RemovePoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint);
					_impl.RoutingPaths.RemovePoint(_lineSegment.ExistingConnections, _lineSegment.EndPoint);
				}
				Orientation orientation = _lineSegment.Orientation;
				if ((int)orientation != 0)
				{
					if ((int)orientation == 1)
					{
						if (flag2)
						{
							if (_nOffset > 0)
							{
								if (((Enum)_lineSegment.StartPoint.Flags).HasFlag((Enum)(object)(PointFlags)4) || ((Enum)_lineSegment.EndPoint.Flags).HasFlag((Enum)(object)(PointFlags)4))
								{
									return null;
								}
							}
							else if (((Enum)_lineSegment.StartPoint.Flags).HasFlag((Enum)(object)(PointFlags)1) || ((Enum)_lineSegment.EndPoint.Flags).HasFlag((Enum)(object)(PointFlags)1))
							{
								return null;
							}
						}
						if (_nOffset > 0)
						{
							_newStartpoint.Flags = (PointFlags)(_newStartpoint.Flags | 1);
							_newEndpoint.Flags = (PointFlags)(_newEndpoint.Flags | 1);
							if (val.IsControlpoint && _newStartpoint.X > val.X && _lineSegment.StartPoint.X < val.X)
							{
								return null;
							}
							if (val2.IsControlpoint && _newEndpoint.X > val2.X && _lineSegment.EndPoint.X < val2.X)
							{
								return null;
							}
							_action = MovingLineAction.PositiveOffsetVertical;
						}
						else
						{
							_newStartpoint.Flags = (PointFlags)(_newStartpoint.Flags | 4);
							_newEndpoint.Flags = (PointFlags)(_newEndpoint.Flags | 4);
							if (val.IsControlpoint && _newStartpoint.X < val.X && _lineSegment.StartPoint.X > val.X)
							{
								return null;
							}
							if (val2.IsControlpoint && _newEndpoint.X < val2.X && _lineSegment.EndPoint.X > val2.X)
							{
								return null;
							}
							_action = MovingLineAction.NegativeOffsetVertical;
						}
					}
				}
				else
				{
					if (((Enum)_routingTable.GetPointFlags(_newStartpoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)5) && ((Enum)_routingTable.GetPointFlags(_newEndpoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)5))
					{
						return null;
					}
					if (flag2)
					{
						if (_nOffset > 0)
						{
							if (((Enum)_lineSegment.StartPoint.Flags).HasFlag((Enum)(object)(PointFlags)8) || ((Enum)_lineSegment.EndPoint.Flags).HasFlag((Enum)(object)(PointFlags)8))
							{
								return null;
							}
						}
						else if (((Enum)_lineSegment.StartPoint.Flags).HasFlag((Enum)(object)(PointFlags)2) || ((Enum)_lineSegment.EndPoint.Flags).HasFlag((Enum)(object)(PointFlags)2))
						{
							return null;
						}
					}
					if (_nOffset > 0)
					{
						_newStartpoint.Flags = (PointFlags)(_newStartpoint.Flags | 2);
						_newEndpoint.Flags = (PointFlags)(_newEndpoint.Flags | 2);
						if (val.IsControlpoint && _newStartpoint.Y < val.Y && _lineSegment.StartPoint.Y > val.Y)
						{
							return null;
						}
						if (val2.IsControlpoint && _newEndpoint.Y > val2.Y && _lineSegment.EndPoint.Y < val2.Y)
						{
							return null;
						}
						if (val != null)
						{
							val.Flags = (PointFlags)(val.Flags | 8);
						}
						if (val2 != null)
						{
							val2.Flags = (PointFlags)(val2.Flags | 8);
						}
						_action = MovingLineAction.PositiveOffsetHorizontal;
					}
					else
					{
						_newStartpoint.Flags = (PointFlags)(_newStartpoint.Flags | 8);
						_newEndpoint.Flags = (PointFlags)(_newEndpoint.Flags | 8);
						if (((Enum)_routingTable.GetPointFlags(_newStartpoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)256))
						{
							_impl.RoutingPaths.RemovePoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint);
						}
						if (((Enum)_routingTable.GetPointFlags(_newEndpoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)256))
						{
							_impl.RoutingPaths.RemovePoint(_lineSegment.ExistingConnections, _lineSegment.EndPoint);
						}
						if (val.IsControlpoint && _newStartpoint.Y < val.Y && _lineSegment.StartPoint.Y > val.Y)
						{
							return null;
						}
						if (val2.IsControlpoint && _newEndpoint.Y > val2.Y && _lineSegment.EndPoint.Y < val2.Y)
						{
							return null;
						}
						if (val != null)
						{
							val.Flags = (PointFlags)(val.Flags | 2);
						}
						if (val2 != null)
						{
							val2.Flags = (PointFlags)(val2.Flags | 2);
						}
						_action = MovingLineAction.NegativeOffsetHorizontal;
					}
				}
				if (flag2)
				{
					_impl.RoutingPaths.InsertPoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint, _newStartpoint);
					_impl.RoutingPaths.InsertPoint(_lineSegment.ExistingConnections, _newStartpoint, _newEndpoint);
				}
				else
				{
					if (_routingTable.IsJoint(_newEndpoint.X, _newEndpoint.Y))
					{
						ICFCPoint newEndpoint = _newEndpoint;
						newEndpoint.Flags = (PointFlags)(newEndpoint.Flags | 0x10);
					}
					ICFCPoint val3 = null;
					if (val != null && val.IsControlpoint && val.ToPoint() == _newStartpoint.ToPoint())
					{
						ICFCPoint newStartpoint = _newStartpoint;
						newStartpoint.Flags = (PointFlags)(newStartpoint.Flags | 0x100);
					}
					IntermediateJointMode mode = IntermediateJointMode.None;
					Point ptJointOrCandidate = Point.Empty;
					if (MovementAffectsJoint(out mode, out ptJointOrCandidate))
					{
						bool flag5 = false;
						val3 = _lineSegment.StartPoint;
						val3.Flags = _routingTable.GetPointFlags(val3.ToPoint());
						orientation = _lineSegment.Orientation;
						if ((int)orientation != 0)
						{
							if ((int)orientation == 1)
							{
								lList = (LList<long>)GetNotAffectedConnections();
								if (_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y).Count() > 2 && !((Enum)_routingTable.GetPointFlags(_lineSegment.StartPoint.ToPoint())).HasFlag((Enum)(object)(PointFlags)15))
								{
									ICFCPoint startPoint = _lineSegment.StartPoint;
									startPoint.Flags = (PointFlags)(startPoint.Flags & -17);
									flag3 = true;
								}
								else if (_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y).Count() == 2)
								{
									if ((_nOffset < 0 && !_routingTable.GetConnectionIds(_lineSegment.StartPoint.X + 1, _lineSegment.StartPoint.Y).Any()) || (_nOffset > 0 && !_routingTable.GetConnectionIds(_lineSegment.StartPoint.X - 1, _lineSegment.StartPoint.Y).Any()) || ((Enum)_lineSegment.StartPoint.Flags).HasFlag((Enum)(object)(PointFlags)5))
									{
										ICFCPoint startPoint2 = _lineSegment.StartPoint;
										startPoint2.Flags = (PointFlags)(startPoint2.Flags & -17);
										flag3 = true;
									}
								}
								else if (_routingTable.GetConnectionIds(_newStartpoint.X, _newStartpoint.Y).Any())
								{
									flag5 = true;
								}
							}
						}
						else
						{
							bool flag6 = false;
							ICFCPoint obj = val3;
							obj.Flags = (PointFlags)(obj.Flags & -5);
							ICFCPoint startPoint3 = _lineSegment.StartPoint;
							startPoint3.Flags = (PointFlags)(startPoint3.Flags & -5);
							flag3 = true;
							lList = (LList<long>)GetNotAffectedConnections();
							switch (_action)
							{
							case MovingLineAction.NegativeOffsetHorizontal:
							{
								ICFCPoint obj3 = val3;
								obj3.Flags = (PointFlags)(obj3.Flags | 2);
								flag6 = _routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y - 1).Any();
								break;
							}
							case MovingLineAction.PositiveOffsetHorizontal:
							{
								ICFCPoint obj2 = val3;
								obj2.Flags = (PointFlags)(obj2.Flags | 8);
								flag6 = _routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y + 1).Any();
								break;
							}
							}
							if (flag6 && _routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y).Count() == 2)
							{
								ICFCPoint startPoint4 = _lineSegment.StartPoint;
								startPoint4.Flags = (PointFlags)(startPoint4.Flags & -17);
								flag3 = true;
							}
						}
						if (_routingTable.GetConnectionIds(_newStartpoint.X, _newStartpoint.Y).Any())
						{
							ICFCPoint newStartpoint2 = _newStartpoint;
							newStartpoint2.Flags = (PointFlags)(newStartpoint2.Flags | 0x10);
						}
						foreach (long connectionId in _routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y))
						{
							ICFCRoutingConnection val4 = null;
							if (_impl.RoutingPaths is ICFCConnectionPathTable3)
							{
								val4 = ((ICFCConnectionPathTable3)_impl.RoutingPaths).GetConnection(connectionId);
							}
							if (val4 == null)
							{
								val4 = Common.CreateCFCRoutingConnection(connectionId, _adapter.Host);
							}
							if (lList.Contains(connectionId))
							{
								if (flag3)
								{
									_impl.RoutingPaths.ReplacePoint((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { val4 }, _lineSegment.StartPoint, _lineSegment.StartPoint);
								}
								if (flag5)
								{
									_impl.RoutingPaths.ReplacePoint((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { val4 }, _newStartpoint, _newStartpoint);
								}
							}
							else if (!_lineSegment.ExistingConnections.Contains(val4) && _lineSegment.ExistingConnections is IList<ICFCRoutingConnection>)
							{
								(_lineSegment.ExistingConnections as IList<ICFCRoutingConnection>).Add(val4);
							}
						}
						if (!_routingTable.GetConnectionIds(_newStartpoint.X, _newStartpoint.Y).Any())
						{
							ICFCPoint newStartpoint3 = _newStartpoint;
							newStartpoint3.Flags = (PointFlags)(newStartpoint3.Flags & -17);
						}
						if (mode != 0)
						{
							if (mode.HasFlag(IntermediateJointMode.Joint))
							{
								MarktIntermediatePointAsJoint(ptJointOrCandidate, bMark: false);
							}
							if (mode.HasFlag(IntermediateJointMode.JointCandidate))
							{
								MarktIntermediatePointAsJoint(ptJointOrCandidate, bMark: true);
							}
						}
					}
					bool isJoint = val.IsJoint;
					_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint, _newStartpoint);
					if (val3 != null && (int)_lineSegment.Orientation == 0 && _routingTable.IsJoint(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y) && val.X != _lineSegment.StartPoint.X)
					{
						_impl.RoutingPaths.InsertPoint(_lineSegment.ExistingConnections, val, val3);
						flag4 = true;
					}
					else if (val3 != null && (int)_lineSegment.Orientation == 1 && _routingTable.IsJoint(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y) && _routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y).Except(_lineSegment.ExistingConnections.Select((ICFCRoutingConnection p) => p.ConnectionId)).Count() > 0 && isJoint && val.ToPoint() != _newStartpoint.ToPoint())
					{
						if (_nOffset > 0)
						{
							_impl.RoutingPaths.InsertPoint(_lineSegment.ExistingConnections, val, val3);
							flag4 = true;
						}
						else if (_action == MovingLineAction.NegativeOffsetVertical && isJoint && _newStartpoint.X < val.X)
						{
							_impl.RoutingPaths.RemovePoint(_lineSegment.ExistingConnections, val);
						}
					}
					if (val2 != null && val2.IsControlpoint && val2.ToPoint() == _newEndpoint.ToPoint())
					{
						ICFCPoint newEndpoint2 = _newEndpoint;
						newEndpoint2.Flags = (PointFlags)(newEndpoint2.Flags | 0x100);
					}
					_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.EndPoint, _newEndpoint);
				}
			}
			ConnectionRoutingVisitor connectionRoutingVisitor = new ConnectionRoutingVisitor(_adapter, null);
			((ICFCImplementationObject)_impl).Accept((ICFCItemVisitor)(object)connectionRoutingVisitor);
			_routingTable = connectionRoutingVisitor.RoutingTable;
			_routingTable.InitFromPathTable(null, _impl.RoutingPaths, bClearPointFlags: true);
			if (_routingTable.CheckPointFlags(_lineSegment.StartPoint))
			{
				foreach (long item2 in lList)
				{
					if (_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y).Contains(item2))
					{
						ICFCRoutingConnection item = Common.CreateCFCRoutingConnection(item2, _adapter.Host);
						_impl.RoutingPaths.ReplacePoint((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { item }, _lineSegment.StartPoint, _lineSegment.StartPoint);
					}
				}
				if (flag4)
				{
					_impl.RoutingPaths.ReplacePoint(_lineSegment.ExistingConnections, _lineSegment.StartPoint, _lineSegment.StartPoint);
				}
			}
			if (_routingTable.CheckPointFlags(_newStartpoint))
			{
				foreach (ICFCRoutingConnection existingConnection in _lineSegment.ExistingConnections)
				{
					_impl.RoutingPaths.ReplacePoint((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { existingConnection }, _newStartpoint, _newStartpoint);
				}
			}
			RecreatePathPoints();
			CheckControlpoints();
			_routingTable.InitFromPathTable(null, _impl.RoutingPaths, bClearPointFlags: true);
			_routingTable.CheckPointFlags(_newStartpoint);
			_routingTable.CheckPointFlags(_newEndpoint);
			if (val != null)
			{
				_routingTable.CheckPointFlags(val);
			}
			if (val2 != null)
			{
				_routingTable.CheckPointFlags(val2);
			}
			foreach (ICFCRoutingConnection existingConnection2 in _lineSegment.ExistingConnections)
			{
				if (existingConnection2 is ICFCRoutingConnection2)
				{
					((ICFCRoutingConnection2)existingConnection2).IsLocked = true;
				}
			}
		}
		return null;
	}

	private IList<long> GetNotAffectedConnections()
	{
		LList<long> lList = new LList<long>();
		switch (_action)
		{
		case MovingLineAction.NegativeOffsetVertical:
		case MovingLineAction.PositiveOffsetVertical:
			if (_lineSegment.EndPoint.Y > _lineSegment.StartPoint.Y)
			{
				lList.AddRange(_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y - 1));
				lList.AddRange(_routingTable.GetConnectionIds(_lineSegment.StartPoint.X + 1, _lineSegment.StartPoint.Y));
			}
			else if (_lineSegment.EndPoint.Y < _lineSegment.StartPoint.Y)
			{
				lList.AddRange(_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y + 1));
				lList.AddRange(_routingTable.GetConnectionIds(_lineSegment.StartPoint.X + 1, _lineSegment.StartPoint.Y));
			}
			break;
		case MovingLineAction.PositiveOffsetHorizontal:
		case MovingLineAction.NegativeOffsetHorizontal:
			lList.AddRange(_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y + 1));
			lList.AddRange(_routingTable.GetConnectionIds(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y - 1));
			break;
		}
		return lList;
	}

	private void RecreatePathPoints()
	{
		//IL_0203: Unknown result type (might be due to invalid IL or missing references)
		//IL_02a9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0314: Unknown result type (might be due to invalid IL or missing references)
		LDictionary<ICFCConnection, Point> lDictionary = new LDictionary<ICFCConnection, Point>();
		object obj = ((ICloneable)_impl.RoutingPaths).Clone();
		ICFCConnectionPathTable routingPaths = (ICFCConnectionPathTable)((obj is ICFCConnectionPathTable) ? obj : null);
		try
		{
			foreach (ICFCRoutingConnection existingConnection in _lineSegment.ExistingConnections)
			{
				ICFCItem obj2 = ((ICFCImplementationObject)_impl).Find(existingConnection.ConnectionId);
				ICFCConnection val = (ICFCConnection)(object)((obj2 is ICFCConnection) ? obj2 : null);
				if (val == null)
				{
					continue;
				}
				GfxCell cellForItem = _adapter.GetCellForItem(val.SourcePinId);
				if (cellForItem == null)
				{
					continue;
				}
				Point absoluteLocation = cellForItem.AbsoluteLocation;
				Point value = _adapter.PixelToGrid(absoluteLocation);
				foreach (long connectionId in _routingTable.GetConnectionIds(value.X, value.Y))
				{
					ICFCItem obj3 = ((ICFCImplementationObject)_impl).Find(connectionId);
					ICFCConnection key = (ICFCConnection)(object)((obj3 is ICFCConnection) ? obj3 : null);
					lDictionary[key] = value;
				}
			}
			foreach (KeyValuePair<ICFCConnection, Point> item in lDictionary)
			{
				ICFCRoutingConnection val2 = Common.CreateCFCRoutingConnection(((ICFCItem)item.Key).Id, _adapter.Host);
				if (!(_impl.RoutingPaths is ICFCConnectionPathTable3))
				{
					continue;
				}
				GfxCell cellForItem2 = _adapter.GetCellForItem(item.Key.DestinationPinId);
				if (cellForItem2 == null)
				{
					continue;
				}
				Point point = _adapter.PixelToGrid(cellForItem2.AbsoluteLocation);
				IEnumerable<Point> enumerable = _routingTable.WalkConnection(_routingTable.GetIndex(point.X, point.Y), item.Value, point, bCompleteRoute: true);
				if (enumerable == null)
				{
					break;
				}
				ICFCConnectionPathTable routingPaths2 = _impl.RoutingPaths;
				((ICFCConnectionPathTable3)((routingPaths2 is ICFCConnectionPathTable3) ? routingPaths2 : null)).ClearConnectionPoints((IEnumerable<ICFCRoutingConnection>)new LList<ICFCRoutingConnection> { val2 });
				Point lastHandledPoint = item.Value;
				_impl.RoutingPaths.AddPoint(val2, item.Value, _routingTable.GetPointFlags(item.Value), false, false);
				foreach (Point item2 in enumerable)
				{
					if (_routingTable.IsJoint(item2.X, item2.Y) || _routingTable.IsBend(item2.X, item2.Y, _routingTable.GetDirection(lastHandledPoint, item2), ((ICFCItem)item.Key).Id) || _routingTable.IsControlpoint(item2.X, item2.Y))
					{
						_impl.RoutingPaths.AddPoint(val2, item2, _routingTable.GetPointFlags(item2), _routingTable.IsJoint(item2.X, item2.Y), false);
						_routingTable.CheckPointFlags(_impl.RoutingPaths.GetPoints(val2).Last());
					}
					else if (item2 == point)
					{
						_impl.RoutingPaths.AddPoint(val2, item2, _routingTable.GetPointFlags(item2), false, false);
					}
					lastHandledPoint = item2;
				}
			}
		}
		catch (Exception)
		{
			_impl.RoutingPaths = routingPaths;
		}
	}

	private bool MovementAffectsJoint(out IntermediateJointMode mode, out Point ptJointOrCandidate)
	{
		//IL_0222: Unknown result type (might be due to invalid IL or missing references)
		//IL_0228: Invalid comparison between Unknown and I4
		//IL_025a: Unknown result type (might be due to invalid IL or missing references)
		bool flag = false;
		ptJointOrCandidate = Point.Empty;
		mode = IntermediateJointMode.None;
		if (_routingTable.IsJoint(_lineSegment.StartPoint.X, _lineSegment.StartPoint.Y))
		{
			flag = true;
		}
		if (_routingTable.IsJoint(_newStartpoint.X, _newStartpoint.Y))
		{
			flag = true;
		}
		int num = 0;
		int num2 = 0;
		int num3 = 0;
		switch (_action)
		{
		case MovingLineAction.PositiveOffsetVertical:
			num3 = _lineSegment.StartPoint.Y;
			num2 = _newStartpoint.X;
			num = _lineSegment.StartPoint.X;
			break;
		case MovingLineAction.NegativeOffsetVertical:
			num3 = _lineSegment.StartPoint.Y;
			num = _newStartpoint.X;
			num2 = _lineSegment.StartPoint.X;
			break;
		case MovingLineAction.NegativeOffsetHorizontal:
			num3 = _lineSegment.StartPoint.X;
			num = _newStartpoint.Y;
			num2 = _lineSegment.StartPoint.Y;
			break;
		case MovingLineAction.PositiveOffsetHorizontal:
			num3 = _lineSegment.StartPoint.X;
			num2 = _newStartpoint.Y;
			num = _lineSegment.StartPoint.Y;
			break;
		}
		Point? point = null;
		bool flag2 = true;
		for (int i = num + 1; i < num2; i++)
		{
			Point empty = Point.Empty;
			Point empty2 = Point.Empty;
			if (_action == MovingLineAction.PositiveOffsetVertical || _action == MovingLineAction.NegativeOffsetVertical)
			{
				empty = new Point(i, num3);
				empty2 = new Point(i + 1, num3);
			}
			else
			{
				empty = new Point(num3, i);
				empty2 = new Point(num3, i + 1);
			}
			IEnumerable<long> source = _routingTable.GetConnectionIds(empty.X, empty.Y).Except(_lineSegment.ExistingConnections.Select((ICFCRoutingConnection p) => p.ConnectionId));
			if (_routingTable.IsJoint(empty.X, empty.Y))
			{
				if ((int)_lineSegment.Orientation == 1 && _action == MovingLineAction.NegativeOffsetVertical && source.Count() == 1)
				{
					mode |= IntermediateJointMode.Joint;
					ptJointOrCandidate = empty;
					flag = flag || true;
					break;
				}
				if ((int)_lineSegment.Orientation == 0 && source.Count() == 1)
				{
					mode |= IntermediateJointMode.Joint;
					ptJointOrCandidate = empty;
					flag = flag || true;
					break;
				}
			}
			else
			{
				if (!point.HasValue && _routingTable.GetConnectionIds(empty.X, empty.Y).Any() && !flag2 && source.Count() > 0)
				{
					mode |= IntermediateJointMode.JointCandidate;
					ptJointOrCandidate = empty;
					flag = flag || true;
					break;
				}
				if (point.HasValue && !_routingTable.GetConnectionIds(empty2.X, empty2.Y).Any() && source.Count() > 0)
				{
					mode |= IntermediateJointMode.JointCandidate;
					ptJointOrCandidate = empty;
					flag = flag || true;
					break;
				}
			}
			if (_routingTable.GetConnectionIds(empty.X, empty.Y).Any())
			{
				point = empty;
			}
			flag2 = false;
		}
		return flag;
	}

	private void MarktIntermediatePointAsJoint(Point ptJointOrCandidate, bool bMark)
	{
		//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b4: Unknown result type (might be due to invalid IL or missing references)
		if (!(ptJointOrCandidate != Point.Empty))
		{
			return;
		}
		foreach (long connectionId in _routingTable.GetConnectionIds(ptJointOrCandidate.X, ptJointOrCandidate.Y))
		{
			ICFCRoutingConnection val = Common.CreateCFCRoutingConnection(connectionId, _adapter.Host);
			ICFCPoint[] points = _impl.RoutingPaths.GetPoints(val);
			if (points == null)
			{
				continue;
			}
			ICFCPoint val2 = points.FirstOrDefault((ICFCPoint p) => p.X == ptJointOrCandidate.X && p.Y == ptJointOrCandidate.Y);
			if (val2 != null)
			{
				if (bMark)
				{
					val2.Flags = (PointFlags)(val2.Flags | 0x10);
				}
				else
				{
					val2.Flags = (PointFlags)(val2.Flags & -17);
				}
				_impl.RoutingPaths.ReplacePoint((IEnumerable<ICFCRoutingConnection>)new List<ICFCRoutingConnection> { val }, val2, val2);
			}
		}
	}

	private void HandleStartpointIfControlpoint(ICFCPoint newStartpoint)
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Invalid comparison between Unknown and I4
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Invalid comparison between Unknown and I4
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		Orientation orientation;
		if (_nOffset > 0)
		{
			orientation = _lineSegment.Orientation;
			if ((int)orientation != 0)
			{
				if ((int)orientation == 1)
				{
					newStartpoint.Flags = (PointFlags)(newStartpoint.Flags | 1);
					_action = MovingLineAction.PositiveOffsetVertical;
				}
			}
			else
			{
				newStartpoint.Flags = (PointFlags)(newStartpoint.Flags | 2);
				_action = MovingLineAction.PositiveOffsetHorizontal;
			}
			return;
		}
		orientation = _lineSegment.Orientation;
		if ((int)orientation != 0)
		{
			if ((int)orientation == 1)
			{
				newStartpoint.Flags = (PointFlags)(newStartpoint.Flags | 4);
				_action = MovingLineAction.NegativeOffsetVertical;
			}
		}
		else
		{
			newStartpoint.Flags = (PointFlags)(newStartpoint.Flags | 8);
			_action = MovingLineAction.NegativeOffsetHorizontal;
		}
	}

	private void HandleEndpointIfControlpoint(ICFCPoint newEndpoint)
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_005a: Invalid comparison between Unknown and I4
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Invalid comparison between Unknown and I4
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		Orientation orientation;
		if (_nOffset > 0)
		{
			orientation = _lineSegment.Orientation;
			if ((int)orientation != 0)
			{
				if ((int)orientation == 1)
				{
					newEndpoint.Flags = (PointFlags)(newEndpoint.Flags | 1);
					_action = MovingLineAction.PositiveOffsetVertical;
				}
			}
			else
			{
				newEndpoint.Flags = (PointFlags)(newEndpoint.Flags | 2);
				_action = MovingLineAction.PositiveOffsetHorizontal;
			}
			return;
		}
		orientation = _lineSegment.Orientation;
		if ((int)orientation != 0)
		{
			if ((int)orientation == 1)
			{
				newEndpoint.Flags = (PointFlags)(newEndpoint.Flags | 4);
				_action = MovingLineAction.NegativeOffsetVertical;
			}
		}
		else
		{
			newEndpoint.Flags = (PointFlags)(newEndpoint.Flags | 8);
			_action = MovingLineAction.NegativeOffsetHorizontal;
		}
	}

	private void CheckControlpoints()
	{
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0094: Unknown result type (might be due to invalid IL or missing references)
		//IL_009a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0083: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0112: Unknown result type (might be due to invalid IL or missing references)
		//IL_0118: Unknown result type (might be due to invalid IL or missing references)
		//IL_0101: Unknown result type (might be due to invalid IL or missing references)
		//IL_0108: Unknown result type (might be due to invalid IL or missing references)
		foreach (ICFCPoint controlpoint in _impl.RoutingPaths.GetControlpoints())
		{
			if (_routingTable.GetBottomConnectionIds(controlpoint.X, controlpoint.Y - 1).Count() == 0)
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags & -3);
			}
			else
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags | 2);
			}
			if (_routingTable.GetTopConnectionIds(controlpoint.X, controlpoint.Y + 1).Count() == 0)
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags & -9);
			}
			else
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags | 8);
			}
			if (_routingTable.GetLeftConnectionIds(controlpoint.X + 1, controlpoint.Y).Count() == 0)
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags & -5);
			}
			else
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags | 4);
			}
			if (_routingTable.GetRightConnectionIds(controlpoint.X - 1, controlpoint.Y).Count() == 0)
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags & -2);
			}
			else
			{
				controlpoint.Flags = (PointFlags)(controlpoint.Flags | 1);
			}
		}
	}

	private int CreateNewPoints()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fb: Invalid comparison between Unknown and I4
		int num = 0;
		_newStartpoint.Flags = (PointFlags)(((Enum)_lineSegment.StartPoint.Flags).HasFlag((Enum)(object)(PointFlags)256) ? (_lineSegment.StartPoint.Flags & -257) : _lineSegment.StartPoint.Flags);
		_newStartpoint.IsJoint = _lineSegment.StartPoint.IsJoint;
		_newEndpoint.Flags = (PointFlags)(((Enum)_lineSegment.EndPoint.Flags).HasFlag((Enum)(object)(PointFlags)256) ? (_lineSegment.EndPoint.Flags & -257) : _lineSegment.EndPoint.Flags);
		_newEndpoint.IsJoint = _lineSegment.EndPoint.IsJoint;
		Orientation orientation = _lineSegment.Orientation;
		if ((int)orientation != 0)
		{
			if ((int)orientation == 1)
			{
				num = _pointGrid.X - _lineSegment.StartPoint.X;
				_newStartpoint.X = _lineSegment.StartPoint.X + num;
				_newStartpoint.Y = _lineSegment.StartPoint.Y;
				_newEndpoint.X = _lineSegment.EndPoint.X + num;
				_newEndpoint.Y = _lineSegment.EndPoint.Y;
			}
		}
		else
		{
			num = _pointGrid.Y - _lineSegment.StartPoint.Y;
			_newStartpoint.Y = _lineSegment.StartPoint.Y + num;
			_newStartpoint.X = _lineSegment.StartPoint.X;
			_newEndpoint.Y = _lineSegment.EndPoint.Y + num;
			_newEndpoint.X = _lineSegment.EndPoint.X;
		}
		return num;
	}
}
