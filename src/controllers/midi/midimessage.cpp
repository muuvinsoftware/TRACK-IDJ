#include "controllers/midi/midiutils.h"

#include "control/controlobject.h"

QDebug operator<<(QDebug debug, MidiOpCode midiOpCode) {
    debug << static_cast<uint8_t>(midiOpCode);
    return debug;
}

qhash_seed_t qHash(MidiOpCode key, qhash_seed_t seed) {
    return qHash(static_cast<uint8_t>(key), seed);
}

MidiKey::MidiKey()
        : status(0),
          control(0) {
}

MidiKey::MidiKey(unsigned char status, unsigned char control)
        : status(status),
          // When it's part of the message, include it. If the message is
          // not two bytes, signify that the second byte is part of the
          // payload with 0xFF.
          control(MidiUtils::isMessageTwoBytes(
              MidiUtils::opCodeFromStatus(status)) ? control : 0xFF) {
}

namespace {

struct ConditionOp {
    const char* text;
    MidiCondition::Op op;
};
// Longest first, so ">=" is not read as ">"
constexpr ConditionOp kConditionOps[] = {
        {"==", MidiCondition::Op::Equal},
        {"!=", MidiCondition::Op::NotEqual},
        {">=", MidiCondition::Op::GreaterOrEqual},
        {"<=", MidiCondition::Op::LessOrEqual},
        {">", MidiCondition::Op::Greater},
        {"<", MidiCondition::Op::Less},
};

} // namespace

bool MidiCondition::isMet() const {
    if (isEmpty()) {
        return true;
    }
    // A control that does not exist (a typo) never holds, without a
    // warning on every MIDI message
    const ControlObject* pControl = ControlObject::getControl(control,
            ControlFlag::NoAssertIfMissing | ControlFlag::NoWarnIfMissing);
    if (!pControl) {
        return false;
    }
    const double current = pControl->get();
    switch (op) {
    case Op::Equal:
        return current == value;
    case Op::NotEqual:
        return current != value;
    case Op::Greater:
        return current > value;
    case Op::Less:
        return current < value;
    case Op::GreaterOrEqual:
        return current >= value;
    case Op::LessOrEqual:
        return current <= value;
    }
    return true;
}

MidiCondition MidiCondition::parse(const QString& text, bool* pOk) {
    MidiCondition condition;
    QString rest = text.trimmed();
    if (pOk) {
        *pOk = true;
    }
    if (rest.isEmpty()) {
        return condition;
    }
    bool negate = false;
    if (rest.startsWith(QChar('!')) && !rest.startsWith(QStringLiteral("!="))) {
        negate = true;
        rest = rest.mid(1).trimmed();
    }
    QString controlText = rest;
    QString valueText;
    for (const ConditionOp& candidate : kConditionOps) {
        const int at = rest.indexOf(QLatin1String(candidate.text));
        if (at > 0) {
            controlText = rest.left(at).trimmed();
            valueText = rest.mid(at + static_cast<int>(qstrlen(candidate.text))).trimmed();
            condition.op = candidate.op;
            break;
        }
    }
    // "[Group],key" (also "[Group] key")
    const int close = controlText.indexOf(QChar(']'));
    if (!controlText.startsWith(QChar('[')) || close < 1) {
        if (pOk) {
            *pOk = false;
        }
        return MidiCondition();
    }
    QString item = controlText.mid(close + 1).trimmed();
    if (item.startsWith(QChar(','))) {
        item = item.mid(1).trimmed();
    }
    if (item.isEmpty() || item.contains(QChar(' '))) {
        if (pOk) {
            *pOk = false;
        }
        return MidiCondition();
    }
    condition.control = ConfigKey(controlText.left(close + 1), item);
    if (valueText.isEmpty()) {
        condition.op = negate ? Op::Equal : Op::NotEqual;
        condition.value = 0.0;
        return condition;
    }
    bool numberOk = false;
    condition.value = valueText.toDouble(&numberOk);
    if (!numberOk) {
        if (pOk) {
            *pOk = false;
        }
        return MidiCondition();
    }
    if (negate) {
        switch (condition.op) {
        case Op::Equal:
            condition.op = Op::NotEqual;
            break;
        case Op::NotEqual:
            condition.op = Op::Equal;
            break;
        case Op::Greater:
            condition.op = Op::LessOrEqual;
            break;
        case Op::Less:
            condition.op = Op::GreaterOrEqual;
            break;
        case Op::GreaterOrEqual:
            condition.op = Op::Less;
            break;
        case Op::LessOrEqual:
            condition.op = Op::Greater;
            break;
        }
    }
    return condition;
}

QString MidiCondition::toString() const {
    if (isEmpty()) {
        return QString();
    }
    const QString key = control.group + QChar(',') + control.item;
    if (op == Op::NotEqual && value == 0.0) {
        return key;
    }
    if (op == Op::Equal && value == 0.0) {
        return QChar('!') + key;
    }
    for (const ConditionOp& candidate : kConditionOps) {
        if (candidate.op == op) {
            return QStringLiteral("%1 %2 %3")
                    .arg(key, QLatin1String(candidate.text), QString::number(value));
        }
    }
    return key;
}